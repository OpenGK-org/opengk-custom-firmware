/*
 * Rear O2 sensor switching and voltage plausibility rate-based monitors
 * (IUMPR). Replaces rbm_swt.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "iumpr.h"

void Reset_state_rbm_ls_down_swt_ef0(void) __asm__("RESET_STATE_RBM_LS_DOWN_SWT_EF0");
void ClrBits_state_rbm_ls_down_swt_efa(void) __asm__("CLRBITS_STATE_RBM_LS_DOWN_SWT_EFA");
void Calc_RBM_LS_Down_Swt(void) __asm__("CALC_RBM_LS_DOWN_SWT");
void Reset_state_rbm_vls_down_plaus_f8a(void) __asm__("RESET_STATE_RBM_VLS_DOWN_PLAUS_F8A");
void ClrBits_state_rbm_vls_down_plaus_f94(void) __asm__("CLRBITS_STATE_RBM_VLS_DOWN_PLAUS_F94");
void Calc_RBM_VLS_Down_Plaus(void) __asm__("CALC_RBM_VLS_DOWN_PLAUS");

#define BIT(n) (1U << (n))
#define swt   state_rbm_ls_down_swt
#define plaus state_rbm_vls_down_plaus
/* bank 1's count of rear O2 sensor switches, in its structure */
#define vls_down_sum (((const unsigned char *)ZS_U16(p_lam_bank1))[0x18A])

void Reset_state_rbm_ls_down_swt_ef0(void)
{
    swt = 0;
    rate_rbm_ls_down_swt = 0xFFFF;
}

void ClrBits_state_rbm_ls_down_swt_efa(void)
{
    swt &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once bank 1 has
   seen c_sum_vls_down_diag_min switches, bit 1 once lv_cat_diag_inh_1 bit
   7 is set, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_LS_Down_Swt(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(swt & BIT(0)) && vls_down_sum >= c_sum_vls_down_diag_min)
        swt |= BIT(0);
    if (!(swt & BIT(1)) && (lv_cat_diag_inh_1 & BIT(7)))
        swt |= BIT(1);
    swt |= BIT(2);
    rate_rbm_ls_down_swt = iumpr_rate(ctr_comp_rbm_ls_down_swt, ctr_cdn_rbm_ls_down_swt);
}

void Reset_state_rbm_vls_down_plaus_f8a(void)
{
    plaus = 0;
    rate_rbm_vls_down_plaus = 0xFFFF;
}

void ClrBits_state_rbm_vls_down_plaus_f94(void)
{
    plaus &= ~BIT(1);
}

/* the same with bit 0 once lv_cp_set_close bit 8 is set */
void Calc_RBM_VLS_Down_Plaus(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(plaus & BIT(0)) && (lv_cp_set_close & BIT(8)))
        plaus |= BIT(0);
    if (!(plaus & BIT(1)) && (lv_cat_diag_inh_1 & BIT(7)))
        plaus |= BIT(1);
    plaus |= BIT(2);
    rate_rbm_vls_down_plaus = iumpr_rate(ctr_comp_rbm_vls_down_plaus, ctr_cdn_rbm_vls_down_plaus);
}
