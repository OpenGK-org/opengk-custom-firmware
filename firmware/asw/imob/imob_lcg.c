/*
 * Immobilizer (SMARTRA): the challenge generator, a 32-bit linear
 * congruential step over the seed at smartra_lcg_seed (low word) and
 * smartra_lcg_const (high word), stirred with the watchdog counter and
 * the coolant temperature. The new seed is the result (R4:R5).
 *
 * Split from imob_smartra_5.a66, which keeps SMARTRA_runtime_auth_sm (it
 * pushes R6 and dispatches into arms that pop it) and the frame handlers
 * ending in its shared tail. Callers read R4 and R5 afterwards
 * (tools/callers.py); the products are the low 32 bits, as mul32 gives.
 */
#include <c166.h>
#include "zone_syms.h"

unsigned long SMARTRA_gen_challenge_lcg(void) __asm__("SMARTRA_GEN_CHALLENGE_LCG");

unsigned long SMARTRA_gen_challenge_lcg(void)
{
    unsigned long s = ((unsigned long)ZS_U16(smartra_lcg_const) << 16 | ZS_U16(smartra_lcg_seed)) +
                      ZS_U16(ctr_wdt_service);

    s = s * tco * 0x4E6DUL + 0x499602D3UL;
    ZS_U16(smartra_lcg_seed) = (unsigned)s;
    ZS_U16(smartra_lcg_const) = (unsigned)(s >> 16);
    return s;
}
