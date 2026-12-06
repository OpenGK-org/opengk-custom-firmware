/*
 * SetBits_SSCTIC_7aa: the SSC transmit interrupt handler, which only
 * clears SSCTIC's request and enable bits (the low byte's 0C0H). Reached
 * through the page-28H trampolines (misc_spin.a66).
 *
 * An `_interrupt(-1)` handler that uses no general register (tools/cc.py;
 * see docs/c-migration.md, interrupt handlers). Split from sys_call.a66.
 */
#include <c166.h>
#include <reg167.h>

void SetBits_SSCTIC_7aa(void) __asm__("SETBITS_SSCTIC_7AA");

void _interrupt(-1) SetBits_SSCTIC_7aa(void)
{
    _bfld(SSCTIC, 0xC0, 0);
}
