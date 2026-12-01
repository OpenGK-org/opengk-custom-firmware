/*
 * Front O2 sensor voltage plausibility rate-based monitor (IUMPR). Replaces
 * plaus_vls.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Reset_state_rbm_vls_up_plaus_50e(void) __asm__("RESET_STATE_RBM_VLS_UP_PLAUS_50E");
void Calc_RBM_VLS_Up_Plaus(void) __asm__("CALC_RBM_VLS_UP_PLAUS");
void ClrBits_state_rbm_vls_up_plaus_5b2(void) __asm__("CLRBITS_STATE_RBM_VLS_UP_PLAUS_5B2");

#define BIT(n) (1U << (n))
#define state state_rbm_vls_up_plaus

void Reset_state_rbm_vls_up_plaus_50e(void)
{
    state = 0;
    rate_rbm_vls_up_plaus = 0xFFFF;
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once bit 4 of the
   diagnosis word at F864H is clear, bit 1 once one of the conditions that
   excuse the monitor is seen, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_VLS_Up_Plaus(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && !(ZS_U16(diag_f864) & BIT(4)))
        state |= BIT(0);
    if (!(state & BIT(1)) &&
        ((lv_cat_diag_inh_1 & BIT(5)) || (lv_dur_igc_0_err & (BIT(0) | BIT(1) | BIT(2) | BIT(3))) ||
         (lv_lam_lim_1_err & (BIT(3) | BIT(11))) || (lv_er_carb_b4 & BIT(4))))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_vls_up_plaus = iumpr_rate(ctr_comp_rbm_vls_up_plaus, ctr_cdn_rbm_vls_up_plaus);
}

void ClrBits_state_rbm_vls_up_plaus_5b2(void)
{
    state &= ~BIT(1);
}
