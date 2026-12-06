/*
 * The CAPCOM outputs' set-up and resets that write extended SFRs (EXTR):
 * Reset_ODP7_230 (P7.6 push-pull input, the request byte g_f5eb from
 * R12, CC30's interrupt 53H, CCM7's channel 30 mode 0AH), Reset_CC30IC_24e
 * (CC30's interrupt and mode off), Reset_ODP2_262 (P2.13 the same, CC13's
 * interrupt 52H, CCM3's channel 13 mode 0AH), Set_Output_CC29 (CC29 off,
 * then P7.5 low, CC29 at T8's count and mode 0DH, its interrupt 0D0H,
 * as one ATOMIC sequence), Reset_CC29IC_2b4 (CC29 off, P7.5 a high
 * push-pull output), Output_CC5_P2_5_Enable (CC5 off, P2.5 a low
 * push-pull output) and Reset_Dfd62_338 (the output diagnosis' state,
 * capcom_12 bit 15 and XP2's request set, a software interrupt).
 *
 * All far; their callers read nothing they leave (tools/callers.py; the
 * fuel pump's initialisation ends in the bootloader, assumed to read
 * R12-R15, which these don't change). Replaces sys_output.a66 (the
 * functions without ESFR writes are in sys_outc.c).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Reset_ODP7_230(unsigned char r) __asm__("RESET_ODP7_230");
void Reset_CC30IC_24e(void) __asm__("RESET_CC30IC_24E");
void Reset_ODP2_262(unsigned char r) __asm__("RESET_ODP2_262");
void Set_Output_CC29(unsigned char r) __asm__("SET_OUTPUT_CC29");
void Reset_CC29IC_2b4(void) __asm__("RESET_CC29IC_2B4");
void Output_CC5_P2_5_Enable(void) __asm__("OUTPUT_CC5_P2_5_ENABLE");
void Reset_Dfd62_338(void) __asm__("RESET_DFD62_338");

#define U8 ZS_U8

void Reset_ODP7_230(unsigned char r)
{
    _putbit(0, ODP7, 6);
    _putbit(0, DP7, 6);
    U8(g_f5eb) = r;
    U8(g_f5ea) = 1;
    _bfld(CC30IC, 0xFF, 0x53);
    _bfld(CCM7, 0x0F00, 0x0A00);
}

void Reset_CC30IC_24e(void)
{
    _bfld(CC30IC, 0xFF, 0);
    _bfld(CCM7, 0x0F00, 0);
    U8(g_f5ed) = 0;
    U8(capcom_9) = 0;
}

void Reset_ODP2_262(unsigned char r)
{
    _putbit(0, ODP2, 13);
    _putbit(0, DP2, 13);
    U8(g_f5ef) = r;
    U8(g_f5ee) = 1;
    _bfld(CC13IC, 0xFF, 0x52);
    _bfld(CCM3, 0xF0, 0xA0);
}

void Set_Output_CC29(unsigned char r)
{
    _bfld(CC29IC, 0xFF, 0);
    _bfld(CCM7, 0xF0, 0);
    U8(capcom_5) = r;
    /* P7.5 low and the compare armed at T8's count, uninterrupted */
    __asm__ volatile("ATOMIC #04H\n"
                     "\tBCLR P7.5\n"
                     "\tMOV CC29, T8\n"
                     "\tBFLDL CCM7, #0F0H, #0D0H\n"
                     "\tEXTR #01H\n"
                     "\tBFLDL CC29IC, #0FFH, #0D0H" ::: "memory");
}

void Reset_CC29IC_2b4(void)
{
    _bfld(CC29IC, 0xFF, 0);
    _bfld(CCM7, 0xF0, 0);
    _putbit(1, P7, 5);
    _putbit(0, ODP7, 5);
    _putbit(1, DP7, 5);
    U8(capcom_5) = 0;
}

void Output_CC5_P2_5_Enable(void)
{
    _bfld(CC5IC, 0xFF, 0);
    _bfld(CCM1, 0xF0, 0);
    _putbit(0, ODP2, 5);
    _putbit(0, P2, 5);
    _putbit(1, DP2, 5);
}

void Reset_Dfd62_338(void)
{
    _putbit(0, sched_flags2, 9);
    _putbit(0, sched_flags2, 10);
    U8(capcom_0) = 0x50;
    U8(capcom_1) = 0;
    U8(capcom_2) = 0;
    U8(capcom_3) = 0;
    U8(capcom_4) = 0;
    _putbit(1, capcom_12, 15);
    _bfld(XP2IC, 0x80, 0x80);
}
