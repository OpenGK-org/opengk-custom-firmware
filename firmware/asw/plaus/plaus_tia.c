/*
 * Intake air temperature plausibility rate-based monitor (IUMPR). Replaces plaus_tia.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Reset_state_rbm_tia_plaus_16e(void) __asm__("RESET_STATE_RBM_TIA_PLAUS_16E");
void ClrBits_state_rbm_tia_plaus_178(void) __asm__("CLRBITS_STATE_RBM_TIA_PLAUS_178");
void Calc_RBM_TIA_Plaus(void) __asm__("CALC_RBM_TIA_PLAUS");

#define BIT(n) (1U << (n))
#define state state_rbm_tia_plaus

void Reset_state_rbm_tia_plaus_16e(void)
{
    state = 0;
    rate_rbm_tia_plaus = 0xFFFF;
}

void ClrBits_state_rbm_tia_plaus_178(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once lv_n_max_isa_err bit 11 is set,
   bit 1 once one of the conditions that excuse the monitor is, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_TIA_Plaus(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lv_n_max_isa_err & BIT(11)))
        state |= BIT(0);
    if (!(state & BIT(1)) && ((lv_cam_err & (BIT(7) | BIT(8) | BIT(10) | BIT(12) | BIT(13) | BIT(14))) ||
        (lv_lam_lim_1_err & (BIT(0) | BIT(1)))))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_tia_plaus = iumpr_rate(ctr_comp_rbm_tia_plaus, ctr_cdn_rbm_tia_plaus);
}
