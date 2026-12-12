/*
 * SSCTINT_handler: the SSC transmit interrupt handler, which only
 * clears SSCTIC's request and enable bits (the low byte's 0C0H). Reached
 * through the page-28H trampolines (misc_spin.a66).
 *
 * An `_interrupt(-1)` handler that uses no general register (tools/cc.py;
 * see docs/c-migration.md, interrupt handlers). Split from sys_call.a66.
 */
#include <c166.h>
#include <reg167.h>

void SSCTINT_handler(void) __asm__("SSCTINT_HANDLER");

void _interrupt(-1) SSCTINT_handler(void)
{
    _bfld(SSCTIC, 0xC0, 0);
}
