/*
 * Oil temperature stuck-sensor rate-based monitor (IUMPR). Replaces
 * stuck_toil.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void ClrBits_state_rbm_toil_stuck_37e(void) __asm__("CLRBITS_STATE_RBM_TOIL_STUCK_37E");
void Calc_RBM_TOil_Stuck(void) __asm__("CALC_RBM_TOIL_STUCK");

#define BIT(n) (1U << (n))
#define state state_rbm_toil_stuck

void ClrBits_state_rbm_toil_stuck_37e(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): bit 0 of the state once the
   pressure error is seen, bit 1 once one of the conditions that excuse the
   monitor is, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_TOil_Stuck(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lv_err_pres_mwss & BIT(13)))
        state |= BIT(0);
    if (!(state & BIT(1)) &&
        ((lv_cam_err & BIT(12)) || (lv_lam_lim_1_err & BIT(1)) || (lv_lam_lim_1_err & BIT(0)) ||
         (lv_can_bus_off_err & BIT(9)) || (lv_can_bus_off_err & BIT(13))))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_toil_stuck = iumpr_rate(ctr_comp_rbm_toil_stuck, ctr_cdn_rbm_toil_stuck);
}
