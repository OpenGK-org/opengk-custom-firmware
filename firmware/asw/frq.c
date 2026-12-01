/*
 * Front O2 sensor switching frequency rate-based monitor (IUMPR). Replaces
 * frq.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Reset_state_rbm_vls_up_frq_5bc(void) __asm__("RESET_STATE_RBM_VLS_UP_FRQ_5BC");
void ClrBits_state_rbm_vls_up_frq_5c6(void) __asm__("CLRBITS_STATE_RBM_VLS_UP_FRQ_5C6");
void Calc_RBM_VLS_Up_Frq(void) __asm__("CALC_RBM_VLS_UP_FRQ");

#define BIT(n) (1U << (n))
#define state state_rbm_vls_up_frq

void Reset_state_rbm_vls_up_frq_5bc(void)
{
    state = 0;
    rate_rbm_vls_up_frq = 0xFFFF;
}

void ClrBits_state_rbm_vls_up_frq_5c6(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once the O2 OBD
   carrier bit 0 and lv_act_diagcps bit 11 are set, bit 1 once one of the
   conditions that excuse the monitor is seen, bit 2 always; the rate
   (iumpr.h). */
void Calc_RBM_VLS_Up_Frq(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lam_bank_1_ls_up_obd2_struct_ls_up_obd2_carrier & BIT(0)) &&
        (lv_act_diagcps & BIT(11)))
        state |= BIT(0);
    if (!(state & BIT(1)) &&
        ((lv_cat_diag_inh_1 & BIT(5)) || (lv_dur_igc_0_err & (BIT(0) | BIT(1) | BIT(2) | BIT(3))) ||
         (lv_lam_lim_1_err & (BIT(3) | BIT(11))) || (lv_er_carb_b4 & BIT(4))))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_vls_up_frq = iumpr_rate(ctr_comp_rbm_vls_up_frq, ctr_cdn_rbm_vls_up_frq);
}
