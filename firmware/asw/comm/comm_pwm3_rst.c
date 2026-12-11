/*
 * Interrupt handlers that count or acknowledge only: T1INT_handler and
 * T8INT_handler (T1's and T8's overflows, counted in t1_hi and t8_hi,
 * the high words Read_T1_Extended and the capture handlers put above them),
 * and Reset_CC28IC_f26 (CC28's request cleared and its mode's low bits off,
 * ssc_req bit 13 set and XP2's request raised with its interrupt
 * enabled: the output diagnosis' software interrupt). Reached through the
 * page-28H trampolines (misc_spin.a66).
 *
 * `_interrupt(-1)` handlers that use no general register (tools/cc.py; see
 * docs/c-migration.md, interrupt handlers). Split from comm_pwm3.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void T1INT_handler(void) __asm__("T1INT_HANDLER");
void T8INT_handler(void) __asm__("T8INT_HANDLER");
void Reset_CC28IC_f26(void) __asm__("RESET_CC28IC_F26");

void _interrupt(-1) T1INT_handler(void)
{
    ZS_U16(t1_hi)++;
}

void _interrupt(-1) T8INT_handler(void)
{
    ZS_U16(t8_hi)++;
}

void _interrupt(-1) Reset_CC28IC_f26(void)
{
    _bfld(CC28IC, 0x80, 0);
    _bfld(CCM7, 0x07, 0);
    _putbit(1, ssc_req, 13);
    _bfld(XP2IC, 0xC0, 0xC0);
}
