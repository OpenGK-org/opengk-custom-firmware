/*
 * The ports' power-on set-up and a few related routines: Init_Msk_Cyl_Tipr
 * (msk_cyl_tipr, the cylinders still due the start's prime injection, from
 * the complemented low nibble of the constant 0F0H at 0A25EAH: all four),
 * Debounce_Port_Inputs (the bits
 * of P3 (85AH), P4.7, P6.5 and P7.7 that differ from their images in
 * lv_im_acin, lv_im_p6_p4 and lv_im_p8_p7 are taken over if they still differ
 * 3 T1 counts later), Init_ECU_Ports (state_out_diag cleared, the ports'
 * levels and directions, the external output latch at 0A000H (page 2)
 * loaded with out_latch = 3BH, all open-drain registers cleared),
 * Init_SSC_Ints (xp2_req_mask/xp2_req_mask_inv, the SSC's receive and error interrupts
 * 69H/68H, XP2's 6AH) and Stop_SSC_Outputs (the SSC off and its interrupts
 * and XP2's cleared, P6.7 set, the latch written three times with
 * out_latch bits 4 and 3 set, 5 T1 counts, then P3.8 an input and
 * P3.9/P3.13 high outputs, sched_flags2 bit 6 and ssc_req cleared).
 *
 * Stop_SSC_Outputs's ATOMIC groups (the interrupt clears; each latch write
 * with the out_latch read before it) are inline assembly, so the
 * protected instructions are the assembly's; so is ODP4's clear (0F1CAH,
 * which reg167.h and REG167.INC don't name). Under EXTR the assembly's
 * `BFLDH DP3_FFC6` is ODP3's high byte and `BFLDL 0FF96H` XP2IC.
 *
 * The two unlabeled, unreachable fragments after Init_Msk_Cyl_Tipr (an
 * injector channel's compare and reset, like Ctl_Ign_Output_CC6's) are
 * gone. All far; callers read nothing they leave (tools/callers.py lists
 * RH1 after Init_Msk_Cyl_Tipr, which it doesn't touch; Stop_All_Outputs's
 * caller passes R13-R15 on to the bootloader: Init_ECU_Ports and
 * Stop_SSC_Outputs leave them alone, the test checks it). Replaces
 * sys_spin_2.a66, whose section was fixed at 0A3BBCH in the page-28H block
 * although only far calls by name reach it: it moves to region A.
 */
#include "tables.h"
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/sys/sys.h"

void Init_SSC_Ints(void) __asm__("INIT_SSC_INTS");

#define U8 ZS_U8
#define U16 ZS_U16
#define TIPR_CYL (*(const unsigned char *)tipr_cyl_cfg__near)                  /* 0A25EAH, page 28H (DPP1): 0F0H */
#define LATCH (*(volatile unsigned _far *)_mkfp(0x2000U, 2))       /* 0A000H, external */

/* out_latch written to the latch, uninterrupted */
#define LATCH_WRITE()                                                   \
    __asm__ volatile("ATOMIC #03H\n"                                    \
                     "\tMOV R4, 0FD06H\n"                               \
                     "\tEXTP #02H, #01H\n"                              \
                     "\tMOV DPP0:0A000H, R4" ::: "r4", "memory")

void Init_Msk_Cyl_Tipr(void)
{
    U8(msk_cyl_tipr) = ~TIPR_CYL & 0x0F;
}

/* bits of x (from a port) that differ from img, within mask */
#define DIFF(x, img, mask) (((x) ^ (img)) & (mask))

void Debounce_Port_Inputs(void)
{
    unsigned p3 = DIFF(P3, U16(lv_im_acin), 0x085A);
    unsigned char p4 = DIFF((U16(lv_im_p6_p4) >> 8) & 0xFF, P4, 0x80);
    unsigned char p6 = DIFF(U16(lv_im_p6_p4) & 0xFF, P6, 0x20);
    unsigned p7 = DIFF((U16(lv_im_p8_p7) >> 8) & 0xFF, P7, 0x80);
    unsigned t0 = T1;

    while ((unsigned)(T1 - t0) < 3)
        ;
    if (p3 != 0)
        U16(lv_im_acin) ^= DIFF(P3, U16(lv_im_acin), p3 & 0x085A);
    if (p4 != 0)
        U16(lv_im_p6_p4) ^= DIFF((U16(lv_im_p6_p4) >> 8) & 0xFF, P4, p4 & 0x80) << 8;
    if (p6 != 0)
        U16(lv_im_p6_p4) ^= DIFF(U16(lv_im_p6_p4) & 0xFF, P6, p6 & 0x20);
    if ((unsigned char)p7 != 0)
        U16(lv_im_p8_p7) ^= DIFF((U16(lv_im_p8_p7) >> 8) & 0xFF, P7, (unsigned char)p7 & 0x80) << 8;
}

void Init_ECU_Ports(void)
{
    _bfld(state_out_diag, 0xFF00, 0);
    _bfld(state_out_diag, 0x00FF, 0);
    _bfld(P2, 0x0200, 0);
    _bfld(DP2, 0x0200, 0x0200);
    _bfld(P3, 0x1400, 0x0400);
    _bfld(DP3, 0x1400, 0x1400);
    _bfld(P4, 0x60, 0x20);
    _bfld(DP4, 0x60, 0x60);
    _bfld(P6, 0xCF, 0x8F);
    _bfld(DP6, 0xCF, 0xCF);
    _bfld(P8, 0x57, 0x03);
    _bfld(DP8, 0x57, 0x57);
    U16(out_latch) = 0x003B;
    LATCH = U16(out_latch);
    _bfld(ODP2, 0x00FF, 0);
    _bfld(ODP3, 0x00FF, 0);
    _bfld(ODP2, 0xFF00, 0);
    _bfld(ODP3, 0xFF00, 0);
    __asm__ volatile("EXTR #01H\n\tBFLDL 0F1CAH, #0FFH, #00H" ::: "memory");    /* ODP4 */
    _bfld(ODP6, 0x00FF, 0);
    _bfld(ODP7, 0x00FF, 0);
    _bfld(ODP8, 0x00FF, 0);
}

void Init_SSC_Ints(void)
{
    U16(xp2_req_mask_inv) = 0x0FFF;
    U16(xp2_req_mask) = 0xF000;
    _bfld(SSCRIC, 0xFF, 0x69);
    _bfld(SSCEIC, 0xFF, 0x68);
    _bfld(XP2IC, 0xFF, 0x6A);
}

void Stop_SSC_Outputs(void)
{
    unsigned t0;

    _putbit(0, SSCCON, 15);
    __asm__ volatile("ATOMIC #04H\n"
                     "\tBFLDL SSCRIC, #0FFH, #00H\n"
                     "\tBFLDL SSCTIC, #0FFH, #00H\n"
                     "\tBFLDL SSCEIC, #0FFH, #00H\n"
                     "\tEXTR #01H\n"
                     "\tBFLDL XP2IC, #0FFH, #00H" ::: "memory");
    _putbit(1, P6, 7);
    _putbit(1, out_latch, 4);
    LATCH_WRITE();
    _putbit(1, out_latch, 4);
    LATCH_WRITE();
    _putbit(1, out_latch, 3);
    LATCH_WRITE();
    t0 = T1;
    while ((unsigned)(T1 - t0) < 5)
        ;
    _putbit(0, DP3, 8);
    _nop();
    _putbit(1, P3, 9);
    _putbit(1, DP3, 9);
    _nop();
    _putbit(1, P3, 13);
    _putbit(1, DP3, 13);
    _putbit(0, sched_flags2, 6);
    ssc_req = 0;
}
