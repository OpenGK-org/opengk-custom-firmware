/*
 * Interrupt handlers that count or acknowledge only: Inc_Dfbb0_bf2 and
 * Inc_Dfbb2_bf8 (T1's and another timer's overflows, counted in
 * ign_cc_mode, the high word Read_T1_Extended puts above T1, and g_fbb2),
 * and Reset_CC28IC_f26 (CC28's request cleared and its mode's low bits off,
 * capcom_12 bit 13 set and XP2's request raised with its interrupt
 * enabled: the output diagnosis' software interrupt). Reached through the
 * page-28H trampolines (misc_spin.a66).
 *
 * `_interrupt(-1)` handlers that use no general register (tools/cc.py; see
 * docs/c-migration.md, interrupt handlers). Split from comm_pwm3.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void Inc_Dfbb0_bf2(void) __asm__("INC_DFBB0_BF2");
void Inc_Dfbb2_bf8(void) __asm__("INC_DFBB2_BF8");
void Reset_CC28IC_f26(void) __asm__("RESET_CC28IC_F26");

void _interrupt(-1) Inc_Dfbb0_bf2(void)
{
    ZS_U16(ign_cc_mode)++;
}

void _interrupt(-1) Inc_Dfbb2_bf8(void)
{
    ZS_U16(g_fbb2)++;
}

void _interrupt(-1) Reset_CC28IC_f26(void)
{
    _bfld(CC28IC, 0x80, 0);
    _bfld(CCM7, 0x07, 0);
    _putbit(1, capcom_12, 13);
    _bfld(XP2IC, 0xC0, 0xC0);
}
