/*
 * MAF master signal: maf_kgh from the meter or the model, maf_mes_fil
 * filtered (or from the volumetric efficiency in the gated states),
 * maf_word from the meter, the throttle-diagnosis map or the manifold
 * model, ramped onto the filtered meter value (lv_maf_puls bits 1 and 2),
 * and maf_mmv; the air model constants, the ambient-pressure prediction
 * factor and the pressure-ratio corrections (Calc_Map_Drv1, near).
 * Replaces maf_variables.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_lv_maf_puls(void) __asm__("SET_LV_MAF_PULS");
void Calc_MAF_Variables(void) __asm__("CALC_MAF_VARIABLES");
void Calc_MAF_Model_Const(void) __asm__("CALC_MAF_MODEL_CONST");
void Calc_AMP_Pred(void) __asm__("CALC_AMP_PRED");
void _near Calc_Map_Drv1(void) __asm__("CALC_MAP_DRV1");

void _near Acq_AMP_Mes(void) __asm__("ACQ_AMP_MES");
void _near Calc_AirCharge_Model(void) __asm__("CALC_AIRCHARGE_MODEL");
void Reset_amp_mdl_026(void) __asm__("RESET_AMP_MDL_026");
void Calc_Prs_Up_Thr(void) __asm__("CALC_PRS_UP_THR");
void Reset_uVar1_082(void) __asm__("RESET_UVAR1_082");
void Calc_AR_Red(void) __asm__("CALC_AR_RED");
void Calc_AMP_Adapt(void) __asm__("CALC_AMP_ADAPT");
void Calc_AMP_Model_PI(void) __asm__("CALC_AMP_MODEL_PI");
void Diag_MAF_TPS_Ratio(void) __asm__("DIAG_MAF_TPS_RATIO");
void ReducedArea_Adapt(void) __asm__("REDUCEDAREA_ADAPT");
void Set_lv_cp_set_close_d074(void) __asm__("SET_LV_CP_SET_CLOSE_D074");
void Calc_HFM_TimeConst(void) __asm__("CALC_HFM_TIMECONST");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Set_lv_maf_puls(void)
{
    Calc_MAF_Model_Const();
    Reset_amp_mdl_026();
    map = amp;
    map_egr_drv1 = 0;
    ZS_U16(lv_maf_cc6a) = 0;
    map_drv1 = 0;
    _putbit(0, lv_maf_puls, 1);
    _putbit(0, lv_maf_puls, 2);
}

/* a flow per stroke to the flow per hour at the engine speed */
static unsigned per_hour(unsigned x)
{
    return multipied_r12_r13_UGT_r14_rets_r4(x, 0xC000, n_C93C << 2);
}

/* the flow from the volumetric efficiency line at the predicted pressure */
static unsigned eff_vol(void)
{
    return sub_r12_r13_rets_r4(Mul_Shift_U16_Sat(eff_vol_slop, map_fg_pred, 11), eff_vol_ofs);
}

/* maf_word from the manifold model, or ramped by c_maf_mes_fil_cssm_lgrd
   onto the filtered meter value while the catalyst heating holds */
static void from_model(void)
{
    unsigned lgrd = c_maf_mes_fil_cssm_lgrd;

    maf_kgh_clc = eff_vol();
    maf_im_mdl = per_hour(maf_kgh_clc);
    if (!TST(lv_maf_puls, 1) && Abs_Diff_U16(maf_im_mdl, maf_mes_fil) <= c_maf_dif_min_ch_cssm)
        _putbit(1, lv_maf_puls, 1);

    if (lc_maf_mes_im_mdl == 0 || !TST(lv_pl, 9) || !TST(lv_ch, 3) || !TST(lv_ct, 0) ||
        TST(abs_def, 2) || t_ast < c_t_min_ast_ch_maf_mes_fil || !TST(lv_maf_puls, 1) ||
        !TST(lv_cp_set_close, 14)) {
        maf_word = maf_im_mdl;
    } else if (TST(lv_maf_puls, 2)) {
        maf_word = maf_mes_fil;
    } else if (maf_word > maf_mes_fil) {
        if (sub_r12_r13_rets_r4(maf_word, maf_mes_fil) > lgrd) {
            maf_word = sub_r12_r13_rets_r4(maf_word, lgrd);
        } else {
            maf_word = maf_mes_fil;
            _putbit(1, lv_maf_puls, 2);
        }
    } else if (sub_r12_r13_rets_r4(maf_mes_fil, maf_word) > lgrd) {
        maf_word = Add_r12_r13_Return_r4(maf_word, lgrd);
    } else {
        maf_word = maf_mes_fil;
        _putbit(1, lv_maf_puls, 2);
    }
}

void Calc_MAF_Variables(void)
{
    unsigned sel = TST(lv_cp_set_close, 14) ? maf_kgh_mes : maf_mdl_mv;
    unsigned last;

    ZS_U16(lv_maf_cc54) = maf_kgh;
    maf_kgh = sel;
    Calc_Prs_Up_Thr();
    Reset_uVar1_082();
    Calc_AR_Red();
    Calc_AMP_Adapt();
    Calc_AMP_Model_PI();
    Calc_Map_Drv1();
    Acq_AMP_Mes();
    Calc_AirCharge_Model();
    Diag_MAF_TPS_Ratio();
    last = maf_word;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4)) {
        maf_mes_fil = eff_vol();
        maf_mes_fil = per_hour(maf_mes_fil);
    } else {
        maf_mes_fil = Interp_U16(maf_mes_fil, maf_mes, c_crlc_maf_mes_fil << 8);
    }

    if (TST(lv_err_tps_det, 4) || TST(lv_amp_ad_rst, 13) || TST(lv_cat_diag_inh_1, 15) ||
        TST(lv_err_tps_det, 10)) {
        if (TST(lv_amp_ad_rst, 11)) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_maf_tps_diag), n_32);
            maf_kgh_clc = Get_IP_Word_2D_Table(CAL_AT(ip_maf_tps_diag));
            maf_word = per_hour(maf_kgh_clc);
        } else {
            maf_kgh_clc = maf_kgh_mes;
            maf_word = maf_mes_fil;
        }
    } else {
        from_model();
    }

    maf_dif = maf_word - last;
    if ((int)c_maf_mmv_hys < (int)maf_dif)
        maf_mmv = maf_word;
    else
        maf_mmv = Interp_U16(maf_mmv, maf_word, c_maf_mmv_dif_crlc << 8);
}

void Calc_MAF_Model_Const(void)
{
    maf_mdl_con_0 = Mul_Shift_U16_Sat(c_ra_vol_im, tia + 300U, 9);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia_maf_mdl_con_1), tia);
    maf_mdl_con_1 = Get_IP_Word_2D_Table(CAL_AT(ip_maf_mdl_con_1));
    Get_IP_Word_Y_Axis(CAL_AT(ldp_teg_egr_maf_egr_con_1), 0);
    ZS_U16(lv_maf_cc36) = Get_IP_Word_2D_Table(CAL_AT(ip_maf_egr_con_1));
    ReducedArea_Adapt();
}

void Calc_AMP_Pred(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ar_red), n_32);
    ZS_U8(g_c322) = Get_IP_Byte_2D_Table(CAL_AT(ip_pred_fac));
    Set_lv_cp_set_close_d074();
    Calc_HFM_TimeConst();
}

/* the predicted manifold pressure (kept below prs_up_thr) as ratios to
   the upstream and exhaust pressures, and the MAF corrections at each */
void _near Calc_Map_Drv1(void)
{
    unsigned p = Sat_Add_S16_v2(map, Mul_Shift_S16(Sat_Add_S16(map_drv1, ZS_U16(lv_maf_cc6a)),
                                                     t_seg_av, 14));

    if (p >= prs_up_thr)
        p = prs_up_thr - 1;
    pq_estim = Div_Frac_U16_Q16(p, prs_up_thr);
    Get_Word_Y_Axis(CAL_AT(ldpm_pq_estim_id_maf_fac_ofs), pq_estim);
    maf_fac_ofs = Read_Word_Far(CAL_AT(id_maf_fac_ofs));
    maf_fac_slop = Read_Word_Far(CAL_AT(id_maf_fac_slop));
    pq_egr_estim = Div_Frac_U16_Q16(p, prs_ex);
    Get_Word_Y_Axis(CAL_AT(ldpm_pq_estim_id_maf_fac_ofs), pq_egr_estim);
    maf_fac_ofs_egr = Read_Word_Far(CAL_AT(id_maf_fac_ofs));
    maf_fac_slop_egr = Read_Word_Far(CAL_AT(id_maf_fac_slop));
}
