/*
 * The CC28 and CC12 outputs switched off: Reset_CC28IC_e22 (CC28's
 * interrupt, an extended SFR, and its mode in CCM7) and
 * Output_CC12_P2_12_Disable (CC12's interrupt and mode in CCM3, P2.12
 * low).
 *
 * Both far. FuelPump_Out_Init calls them on its way into the bootloader
 * (session.a66, CALLS 008H,02018H), which tools/callers.py assumes reads
 * R12-R15: these don't touch R13-R15 (checked in the generated code),
 * nor does anything FuelPump_Out_Init calls after them that is C.
 * Replaces sys_combustion.a66 (the injectors' diagnosis and the session
 * manager are in sys_vbsession.c).
 */
#include <c166.h>
#include <reg167.h>

void Reset_CC28IC_e22(void) __asm__("RESET_CC28IC_E22");
void Output_CC12_P2_12_Disable(void) __asm__("OUTPUT_CC12_P2_12_DISABLE");

void Reset_CC28IC_e22(void)
{
    _bfld(CC28IC, 0xFF, 0);
    _bfld(CCM7, 0x0F, 0);
}

void Output_CC12_P2_12_Disable(void)
{
    CC12IC = 0;
    _bfld(CCM3, 0x0F, 0);
    _putbit(0, P2, 12);
}
