/*
 * Coolant temperature stuck-in-range rate-based monitor (IUMPR). Replaces rng.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Reset_state_rbm_tco_stuck_rng_0e2(void) __asm__("RESET_STATE_RBM_TCO_STUCK_RNG_0E2");
void ClrBits_state_rbm_tco_stuck_rng_0ec(void) __asm__("CLRBITS_STATE_RBM_TCO_STUCK_RNG_0EC");
void Calc_RBM_TCO_Stuck_Rng(void) __asm__("CALC_RBM_TCO_STUCK_RNG");

#define BIT(n) (1U << (n))
#define state state_rbm_tco_stuck_rng

void Reset_state_rbm_tco_stuck_rng_0e2(void)
{
    state = 0;
    rate_rbm_tco_stuck_rng = 0xFFFF;
}

void ClrBits_state_rbm_tco_stuck_rng_0ec(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once lv_n_max_isa_err bit 13 is set,
   bit 1 once bit 12 of it is, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_TCO_Stuck_Rng(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lv_n_max_isa_err & BIT(13)))
        state |= BIT(0);
    if (!(state & BIT(1)) && (lv_n_max_isa_err & BIT(12)))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_tco_stuck_rng = iumpr_rate(ctr_comp_rbm_tco_stuck_rng, ctr_cdn_rbm_tco_stuck_rng);
}
