/*
 * The serial port's interrupt handlers that only acknowledge and pass on:
 * Reset_S0TIC_e34 (transmit, S0TIC), Reset_S0TBIC_e40 (transmit buffer,
 * S0TBIC, an extended SFR) and Reset_S0EIC_e4e (error, S0EIC): each clears
 * its request bit, ORs its CAN scheduler flag (bits 10, 11, 8) from
 * can_sched_flags0 into can_sched_flags1 and copies can_sched_flags2's
 * into can_sched_flags0. Reached through the page-28H trampolines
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

void Reset_S0TIC_e34(void) __asm__("RESET_S0TIC_E34");
void Reset_S0TBIC_e40(void) __asm__("RESET_S0TBIC_E40");
void Reset_S0EIC_e4e(void) __asm__("RESET_S0EIC_E4E");

/* can_sched_flags1.n |= can_sched_flags0.n; can_sched_flags0.n = can_sched_flags2.n */
#define PASS(n)                                                         \
    do {                                                                \
        if (TST(can_sched_flags0, n))                                   \
            _putbit(1, can_sched_flags1, n);                            \
        _putbit(TST(can_sched_flags2, n), can_sched_flags0, n);         \
    } while (0)

void _interrupt(-1) Reset_S0TIC_e34(void)
{
    _putbit(0, S0TIC, 7);
    PASS(10);
}

void _interrupt(-1) Reset_S0TBIC_e40(void)
{
    _putbit(0, S0TBIC, 7);
    PASS(11);
}

void _interrupt(-1) Reset_S0EIC_e4e(void)
{
    _putbit(0, S0EIC, 7);
    PASS(8);
}
