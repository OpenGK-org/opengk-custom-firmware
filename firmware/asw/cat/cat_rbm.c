/*
 * Catalyst diagnosis rate-based monitor (IUMPR). Replaces cat_rbm.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "iumpr.h"

void Set_RBM_Cat_Diag_State(void) __asm__("SET_RBM_CAT_DIAG_STATE");
void Set_RBM_Cat_Diag_State_2(void) __asm__("SET_RBM_CAT_DIAG_STATE_2");
void Calc_RBM_Cat_Diag(void) __asm__("CALC_RBM_CAT_DIAG");

#define BIT(n) (1U << (n))
#define state state_rbm_cat_diag
#define lam_bank1 ((const unsigned char *)ZS_U16(p_lam_bank1))
#define cat_sum (*(const unsigned *)(lam_bank1 + 0x142))   /* in bank 1's structure */

void Set_RBM_Cat_Diag_State(void)
{
    if (conf_cat_eff == 1)
        state = 0;
}

void Set_RBM_Cat_Diag_State_2(void)
{
    if (conf_cat_eff == 1)
        state &= ~BIT(1);
}

/* With the catalyst diagnosis configured (conf_cat_eff 1) and the monitor
   enabled (obd_sf bit 13): state bit 0 once bank 1's sum passes
   c_sum_min_cat_diag, bit 1 once one of the conditions that excuse the
   monitor is seen (lv_lam_lim_1_err bit 11 only with the exhaust below
   c_temp_min_ls_up), bit 2 always; the rate (iumpr.h). */
void Calc_RBM_Cat_Diag(void)
{
    if (conf_cat_eff != 1 || !(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && cat_sum > c_sum_min_cat_diag)
        state |= BIT(0);
    if (!(state & BIT(1)) &&
        ((lv_cat_diag_inh_1 & BIT(3)) || (lv_er_carb_b4 & BIT(4)) ||
         (lv_dur_igc_0_err & (BIT(0) | BIT(1) | BIT(2) | BIT(3))) || (lv_lam_lim_1_err & BIT(3)) ||
         ((lv_lam_lim_1_err & BIT(11)) && teg_dyn < c_temp_min_ls_up)))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_cat_diag = iumpr_rate(ctr_comp_rbm_cat_diag, ctr_cdn_rbm_cat_diag);
}
