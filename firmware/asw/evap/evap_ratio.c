/*
 * EVAP rate-based monitor enable conditions. Replaces evap_ratio.a66.
 * Called from cop.a66 (Calc_Evap_RBM_Cond) and maf/maf_pu.a66 (the reset).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_lv_err_maf_tps_ratio_2_24e(void) __asm__("RESET_LV_ERR_MAF_TPS_RATIO_2_24E");
void Calc_Evap_RBM_Cond(void) __asm__("CALC_EVAP_RBM_COND");

#define BIT(n) (1U << (n))
#define RBM_COND    BIT(14)     /* lv_err_maf_tps_ratio_2: conditions met */
#define DIAG_ACTIVE BIT(11)     /* lv_cdn_diag_maf_dif_ch_int */

void Reset_lv_err_maf_tps_ratio_2_24e(void)
{
    lv_err_maf_tps_ratio_2 &= ~RBM_COND;
    t_ast_evap_rbm = 0;
    tam_st = tam;
    lv_diagcp_cdn_nok &= ~BIT(13);
    lv_diagcp_cdn_nok &= ~BIT(14);
    lv_diagcp_cdn_nok &= ~BIT(15);
    lv_act_diagcps &= ~BIT(0);
    lv_act_diagcps &= ~BIT(1);
    lv_act_diagcps &= ~BIT(2);
}

/* Time after start counts up while the intake air temperature is in range.
   The conditions are met once that time has passed, with the coolant
   temperature at start in range and no warmer than the air temperature at
   start plus a hysteresis. */
void Calc_Evap_RBM_Cond(void)
{
    if (lv_cdn_diag_maf_dif_ch_int & DIAG_ACTIVE)
        return;
    if (tam >= c_tam_min_evap_rbm && tam <= c_tam_max_evap_rbm &&
        t_ast_evap_rbm < c_t_ast_evap_rbm)
        t_ast_evap_rbm++;

    if (lv_err_maf_tps_ratio_2 & RBM_COND)
        return;
    if (t_ast_evap_rbm < c_t_ast_evap_rbm)
        return;
    if (tco_st < c_tco_st_min_evap_rbm || tco_st > c_tco_st_max_evap_rbm)
        return;
    if ((unsigned char)Sat_Add_U8(tam_st, c_tam_st_hys_evap_rbm) < tco_st)
        return;
    lv_err_maf_tps_ratio_2 |= RBM_COND;
}
