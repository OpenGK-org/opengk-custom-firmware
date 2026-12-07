/*
 * The ports' power-on set-up and a few related routines: Read_Coding_Nibble
 * (inj_cc_1, the variant coding, from the complemented low nibble of the
 * byte at 0A25EAH), SpinHalt_a3d48 (despite its name a debounce: the bits
 * of P3 (85AH), P4.7, P6.5 and P7.7 that differ from their images in
 * lv_im_acin, can_fd9e and imob_fda0 are taken over if they still differ
 * 3 T1 counts later), Init_ECU_Ports (state_out_diag cleared, the ports'
 * levels and directions, the external output latch at 0A000H (page 2)
 * loaded with lv_iga_fd06 = 3BH, all open-drain registers cleared),
 * Reset_Dfbae_e8e (g_fbac/g_fbae, the SSC's receive and error interrupts
 * 69H/68H, XP2's 6AH) and SpinHalt_a3eae (the SSC off and its interrupts
 * and XP2's cleared, P6.7 set, the latch written three times with
 * lv_iga_fd06 bits 4 and 3 set, 5 T1 counts, then P3.8 an input and
 * P3.9/P3.13 high outputs, sched_flags2 bit 6 and capcom_12 cleared).
 *
 * SpinHalt_a3eae's ATOMIC groups (the interrupt clears; each latch write
 * with the lv_iga_fd06 read before it) are inline assembly, so the
 * protected instructions are the assembly's; so is ODP4's clear (0F1CAH,
 * which reg167.h and REG167.INC don't name). Under EXTR the assembly's
 * `BFLDH DP3_FFC6` is ODP3's high byte and `BFLDL 0FF96H` XP2IC.
 *
 * The two unlabeled, unreachable fragments after Read_Coding_Nibble (an
 * injector channel's compare and reset, like Ctl_Ign_Output_CC6's) are
 * gone. All far; callers read nothing they leave (tools/callers.py lists
 * RH1 after Read_Coding_Nibble, which it doesn't touch; FuelPump_Out_Init's
 * caller passes R13-R15 on to the bootloader: Init_ECU_Ports and
 * SpinHalt_a3eae leave them alone, the test checks it). Replaces
 * sys_spin_2.a66, whose section was fixed at 0A3BBCH in the page-28H block
 * although only far calls by name reach it: it moves to region A.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Read_Coding_Nibble(void) __asm__("READ_CODING_NIBBLE");
void SpinHalt_a3d48(void) __asm__("SPINHALT_A3D48");
void Init_ECU_Ports(void) __asm__("INIT_ECU_PORTS");
void Reset_Dfbae_e8e(void) __asm__("RESET_DFBAE_E8E");
void SpinHalt_a3eae(void) __asm__("SPINHALT_A3EAE");

#define U8 ZS_U8
#define U16 ZS_U16
#define CODING (*(const unsigned char *)0x65EAU)                  /* 0A25EAH, page 28H (DPP1) */
#define LATCH (*(volatile unsigned _far *)_mkfp(0x2000U, 2))       /* 0A000H, external */

/* lv_iga_fd06 written to the latch, uninterrupted */
#define LATCH_WRITE()                                                   \
    __asm__ volatile("ATOMIC #03H\n"                                    \
                     "\tMOV R4, 0FD06H\n"                               \
                     "\tEXTP #02H, #01H\n"                              \
                     "\tMOV DPP0:0A000H, R4" ::: "r4", "memory")

void Read_Coding_Nibble(void)
{
    U8(inj_cc_1) = ~CODING & 0x0F;
}

/* bits of x (from a port) that differ from img, within mask */
#define DIFF(x, img, mask) (((x) ^ (img)) & (mask))

void SpinHalt_a3d48(void)
{
    unsigned p3 = DIFF(P3, U16(lv_im_acin), 0x085A);
    unsigned char p4 = DIFF((U16(can_fd9e) >> 8) & 0xFF, P4, 0x80);
    unsigned char p6 = DIFF(U16(can_fd9e) & 0xFF, P6, 0x20);
    unsigned p7 = DIFF((U16(imob_fda0) >> 8) & 0xFF, P7, 0x80);
    unsigned t0 = T1;

    while ((unsigned)(T1 - t0) < 3)
        ;
    if (p3 != 0)
        U16(lv_im_acin) ^= DIFF(P3, U16(lv_im_acin), p3 & 0x085A);
    if (p4 != 0)
        U16(can_fd9e) ^= DIFF((U16(can_fd9e) >> 8) & 0xFF, P4, p4 & 0x80) << 8;
    if (p6 != 0)
        U16(can_fd9e) ^= DIFF(U16(can_fd9e) & 0xFF, P6, p6 & 0x20);
    if ((unsigned char)p7 != 0)
        U16(imob_fda0) ^= DIFF((U16(imob_fda0) >> 8) & 0xFF, P7, (unsigned char)p7 & 0x80) << 8;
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
    U16(lv_iga_fd06) = 0x003B;
    LATCH = U16(lv_iga_fd06);
    _bfld(ODP2, 0x00FF, 0);
    _bfld(ODP3, 0x00FF, 0);
    _bfld(ODP2, 0xFF00, 0);
    _bfld(ODP3, 0xFF00, 0);
    __asm__ volatile("EXTR #01H\n\tBFLDL 0F1CAH, #0FFH, #00H" ::: "memory");    /* ODP4 */
    _bfld(ODP6, 0x00FF, 0);
    _bfld(ODP7, 0x00FF, 0);
    _bfld(ODP8, 0x00FF, 0);
}

void Reset_Dfbae_e8e(void)
{
    U16(g_fbae) = 0x0FFF;
    U16(g_fbac) = 0xF000;
    _bfld(SSCRIC, 0xFF, 0x69);
    _bfld(SSCEIC, 0xFF, 0x68);
    _bfld(XP2IC, 0xFF, 0x6A);
}

void SpinHalt_a3eae(void)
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
    _putbit(1, lv_iga_fd06, 4);
    LATCH_WRITE();
    _putbit(1, lv_iga_fd06, 4);
    LATCH_WRITE();
    _putbit(1, lv_iga_fd06, 3);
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
    capcom_12 = 0;
}
