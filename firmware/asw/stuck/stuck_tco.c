/*
 * Coolant temperature stuck rate-based monitor (IUMPR). Replaces stuck_tco.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Set_lv_n_max_isa_err_c903(void) __asm__("SET_LV_N_MAX_ISA_ERR_C903");
void Reset_state_rbm_tco_stuck_04a(void) __asm__("RESET_STATE_RBM_TCO_STUCK_04A");
void ClrBits_state_rbm_tco_stuck_054(void) __asm__("CLRBITS_STATE_RBM_TCO_STUCK_054");
void Calc_RBM_TCO_Stuck(void) __asm__("CALC_RBM_TCO_STUCK");

#define BIT(n) (1U << (n))
#define state state_rbm_tco_stuck

/* with lv_pl bit 4: lv_n_max_isa_err bit 12 set when the pressure error
   (bit 14) or lv_n_max_isa_err bit 14 or 15 is, else cleared (_putbit:
   compiler issue 33) */
void Set_lv_n_max_isa_err_c903(void)
{
    if (!(lv_pl & BIT(4)))
        return;
    _putbit((lv_err_pres_mwss & BIT(14)) || (lv_n_max_isa_err & (BIT(14) | BIT(15))),
            lv_n_max_isa_err, 12);
}

void Reset_state_rbm_tco_stuck_04a(void)
{
    state = 0;
    rate_rbm_tco_stuck = 0xFFFF;
}

void ClrBits_state_rbm_tco_stuck_054(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once lv_n_max_isa_err bit 9 is set,
   bit 1 once one of the conditions that excuse the monitor is, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_TCO_Stuck(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lv_n_max_isa_err & BIT(9)))
        state |= BIT(0);
    if (!(state & BIT(1)) && ((lv_cam_err & (BIT(12) | BIT(14))) || (lv_lam_lim_1_err & (BIT(0) | BIT(1)))))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_tco_stuck = iumpr_rate(ctr_comp_rbm_tco_stuck, ctr_cdn_rbm_tco_stuck);
}
