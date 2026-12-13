/*
 * The serial port's interrupt handlers that only acknowledge and pass on:
 * S0TINT_handler (transmit, S0TIC), S0TBINT_handler (transmit buffer,
 * S0TBIC, an extended SFR) and S0EINT_handler (error, S0EIC): each clears
 * its request bit, ORs its interrupt-deferred event bit (bits 10, 11, 8) from
 * irq_evt_pending into irq_evt_overrun and copies irq_evt_enable's
 * into irq_evt_pending. Reached through the page-28H trampolines
 * (misc_spin.a66) from the bootloader's vectors.
 *
 * Interrupt functions without a vector of their own (`_interrupt(-1)`),
 * which use no general register (checked by tools/cc.py: the interrupted
 * R0 may be another handler's scratch). Split from sys_s0.a66 (now
 * sys_crank.a66, the crank and cam interrupts).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "bits.h"

void S0TINT_handler(void) __asm__("S0TINT_HANDLER");
void S0TBINT_handler(void) __asm__("S0TBINT_HANDLER");
void S0EINT_handler(void) __asm__("S0EINT_HANDLER");

/* irq_evt_overrun.n |= irq_evt_pending.n; irq_evt_pending.n = irq_evt_enable.n */
#define PASS(n)                                                         \
    do {                                                                \
        if (TST(irq_evt_pending, n))                                   \
            _putbit(1, irq_evt_overrun, n);                            \
        _putbit(TST(irq_evt_enable, n), irq_evt_pending, n);         \
    } while (0)

void _interrupt(-1) S0TINT_handler(void)
{
    _putbit(0, S0TIC, 7);
    PASS(10);
}

void _interrupt(-1) S0TBINT_handler(void)
{
    _putbit(0, S0TBIC, 7);
    PASS(11);
}

void _interrupt(-1) S0EINT_handler(void)
{
    _putbit(0, S0EIC, 7);
    PASS(8);
}
