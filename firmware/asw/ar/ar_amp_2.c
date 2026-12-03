/*
 * The air path model's controllers and adaptations: the intake model's
 * filter (maf_mdl, its mean and its difference to the measured air), the
 * reduced throttle area's PI correction (ar_red_dif_p/i_rel) and the
 * ambient pressure model's (amp_mdl_dif_p/i, the integral x 8), both held
 * off after the start and ramped out at full load; the adaptation of the
 * ambient pressure (amp_ad: by the integral at full load, by the lambda
 * controller at idle, by an estimate from the reduced area in part load)
 * and of the reduced area (additive at idle, factor in part load); the hot
 * film's time constant and the controllers' gains by speed and load.
 * Replaces ar_amp_2.a66. Scale_By_TSegAv is near (CALLA, RET); in part
 * load amp_ad_dif keeps its last value while the estimate is within the
 * hysteresis. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_uVar1_082(void) __asm__("RESET_UVAR1_082");
void Calc_AR_Red(void) __asm__("CALC_AR_RED");
void Calc_AMP_Adapt(void) __asm__("CALC_AMP_ADAPT");
void Calc_AMP_Model_PI(void) __asm__("CALC_AMP_MODEL_PI");
void ReducedArea_Adapt(void) __asm__("REDUCEDAREA_ADAPT");
void Calc_HFM_TimeConst(void) __asm__("CALC_HFM_TIMECONST");
void Calc_AMP_Mdl_Dif_I(void) __asm__("CALC_AMP_MDL_DIF_I");
int _near Scale_By_TSegAv(unsigned fac, int x, unsigned shift) __asm__("SCALE_BY_TSEGAV");

unsigned Abs_S16(int a) __asm__("ABS_S16");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define rst lv_amp_ad_rst
#define close lv_cp_set_close
#define W(n) ZS_U16(n)
#define SW(n) ZS_S16(n)

/* x x fac >> shift, scaled by the segment time; never 0 for x != 0 (and
   -1 for x == 0 with a factor) */
int _near Scale_By_TSegAv(unsigned fac, int x, unsigned shift)
{
    int r;

    if (fac == 0)
        return 0;
    r = Mul_S16_Hi(Mul_Shift_S16(x, fac, shift), t_seg_av);
    if (r != 0)
        return r;
    return x > 0 ? 1 : -1;
}

void Reset_uVar1_082(void)
{
    unsigned m = Interp_U16(maf_mdl, maf_thr, W(lv_maf_cca0));
    unsigned mv = (m >> 1) + (maf_mdl >> 1);

    maf_mdl_mv = mv;
    maf_mdl = m;
    maf_mdl_dif = W(lv_maf_cc26) - mv;
}

void Calc_AR_Red(void)
{
    int cor;

    if (t_ast < c_t_ast_ar_red_ctl_deac) {
        ar_red_dif_p_rel = 0;
        ar_red_dif_i_rel = 0;
        ar_red_dif_rel = 0;
    } else if (pq > c_pq_amp_ctl) {             /* full load: ramped out */
        if (ar_red_dif_p_rel != 0)
            ar_red_dif_p_rel = Ramp_Toward_S16(0, ar_red_dif_p_rel, c_lgrd_ar_red_dif_tra);
        if (ar_red_dif_i_rel != 0)
            ar_red_dif_i_rel = Ramp_Toward_S16(0, ar_red_dif_i_rel, c_lgrd_ar_red_dif_tra);
        ar_red_dif_rel = Sat_Add_S16(ar_red_dif_i_rel, ar_red_dif_p_rel);
    } else if (TST(close, 15) || !TST(close, 14)) {
        ar_red_dif_p_rel = 0;
        ar_red_dif_i_rel = 0;
        ar_red_dif_rel = 0;
    } else {
        if (!TST(rst, 0)) {
            ar_red_dif_i_rel = Clamp_S16(Sat_Add_S16(ar_red_dif_i_rel,
                                                     Scale_By_TSegAv(W(lv_maf_cca4), maf_mdl_dif, 8)),
                                         c_ar_red_dif_i_rel_min, c_ar_red_dif_i_rel_max);
            ar_red_dif_p_rel = Mul_Shift_S16(maf_mdl_dif, W(lv_maf_cca2), 8);
        } else {
            ar_red_dif_p_rel = 0;
        }
        ar_red_dif_rel = Sat_Add_S16(ar_red_dif_p_rel, ar_red_dif_i_rel);
    }
    Get_IP_Word_Y_Axis(CAL_AT(ldp_pq__fac_ar_red_cor), pq);
    cor = Read_MD_Signed(ar_red_ad_fac, Get_IP_Byte_2D_Table(CAL_AT(ip_fac_ar_red_cor__pq)));
    ar_red_ad_fac_cor = cor;
    ar_red = Sat_Add_S16_v2(Sat_Add_S16_v2(ar_red_bas, Mul_S16_Hi(Sat_Add_S16(cor, ar_red_dif_rel), ar_red_bas)),
                            ar_red_ad_add);
}

/* the part-load estimate of the ambient pressure from the reduced area */
static void amp_part_load(void)
{
    unsigned n = seg_ctr_amp_ad_pl, red, a, e;

    if (lc_ar_red_ad_ena != 0)
        red = Sat_Add_S16_v2(Sat_Add_S16_v2(ar_red_bas, Mul_S16_Hi(ar_red_ad_fac, ar_red_bas)), ar_red_ad_add);
    else
        red = ar_red_bas;
    if (n == 0) {
        maf_kgh_mmv = maf_kgh;
        ar_red_bas_mmv = red;
    } else {
        maf_kgh_mmv = Interp_U16(maf_kgh_mmv, maf_kgh, (unsigned)c_crlc_maf_kgh_amp_ad_pl << 8);
        ar_red_bas_mmv = Interp_U16(ar_red_bas_mmv, red, (unsigned)c_crlc_ar_red_bas_amp_ad_pl << 8);
    }
    n++;
    if (!TST(lv_ct, 0) || pq >= c_pq_amp_ad_pl || n_32 <= c_n_min_amp_ad_pl ||
        Abs_S16(map_drv1) >= c_map_drv1_max_amp_ad_pl || tps_av < c_tps_min_amp_ad_pl)
        n = 0;
    seg_ctr_amp_ad_pl = n;
    if (n != c_seg_ctr_amp_ad_pl) {
        amp_estim = 0;
        amp_ad_dif = 0;
        return;
    }
    seg_ctr_amp_ad_pl = 0;
    a = Mul_U16_Hi(Mul_U16_Hi(maf_mdl_con_1 << 1, maf_fac_ofs), ar_red_bas_mmv << 1);
    e = Div_U32_U16_Round((unsigned long)maf_kgh_mmv << 8, a);
    e = Sat_Add_U16_FFFF(e, multipied_r12_r13_UGT_r14_rets_r4(maf_fac_slop, map, maf_fac_ofs));
    amp_estim = e;
    if (e > Sat_Add_U16_FFFF(amp_ad, c_amp_ad_pl_hys))
        amp_ad_dif = c_amp_ad_dif_pos;
    else if (e < Sat_Sub_U16(amp_ad, c_amp_ad_pl_hys))
        amp_ad_dif = c_amp_ad_dif_neg;
}

void Calc_AMP_Adapt(void)
{
    if (TST(lv_pl, 4)) {
        amp_ad_dif = 0;
        return;
    }
    if (TST(rst, 5)) {
        amp_ad_dif = 0;
        amp_ad = c_amp_ini;
        amp = amp_ad;
        return;
    }
    if (pq >= c_pq_amp_ad) {
        seg_ctr_amp_ad_pl = 0;
        if (TST(close, 14)) {                   /* full load: by the model's integral */
            if (n_32 > c_n_amp_ad_min && n_32 < c_n_amp_ad_max && !TST(rst, 14) && !TST(rst, 6)) {
                if (++W(g_ccb0) == c_seg_ctr_amp_ad) {
                    amp_ad_dif = Read_MD_Signed(amp_mdl_dif_i_mmv, c_amp_ad_cor_crlc);
                    W(g_ccb0) = 0;
                } else {
                    amp_ad_dif = 0;
                }
            } else {
                amp_ad_dif = 0;
                W(g_ccb0) = 0;
            }
        } else {                                /* by the lambda controller */
            W(g_ccb0) = 0;
            if (!TST(rst, 6) && tco > c_tco_thd_amp_ad && (lam_bank_1_lam_up_lam_up_carrier & 1) &&
                TST(lv_cam_ad_di_ivvt, 8) && TST(state_lam_ctl, 5) && !TST(lv_inh_fsd_cp, 5)) {
                if (SW(lv_cp_cf90) < c_ti_lam_maf_puls_min)
                    amp_ad_dif = c_amp_dif_ti_lam_neg;
                else if (SW(lv_cp_cf90) > c_ti_lam_maf_puls_max)
                    amp_ad_dif = c_amp_dif_ti_lam_pos;
                else
                    amp_ad_dif = 0;
            } else {
                amp_ad_dif = 0;
            }
        }
    } else {
        W(g_ccb0) = 0;
        if (TST(rst, 6)) {
            amp_ad_dif = 0;
            seg_ctr_amp_ad_pl = 0;
        } else if (!TST(close, 14)) {
            amp_estim = 0;
            amp_ad_dif = 0;
            seg_ctr_amp_ad_pl = 0;
        } else {
            amp_part_load();
        }
    }
    amp = amp_ad;
    amp_ad = Clamp_U16(Sat_Add_S16_v2(amp_ad, amp_ad_dif), c_amp_min, c_amp_max);
    if (amp_ad_dif != 0)
        amp_mdl_dif_i = Sat_Sub_S16(amp_mdl_dif_i, Shl3_Sat_S16(amp_ad_dif));
}

void Calc_AMP_Model_PI(void)
{
    if (t_ast < c_t_ast_amp_ctl_deac) {
        amp_mdl_dif_p = 0;
        amp_mdl_dif_i = 0;
        amp_mdl_dif = 0;
    } else if (pq <= c_pq_amp_ctl) {
        if (amp_mdl_dif_p != 0)
            amp_mdl_dif_p = Ramp_Toward_S16(0, amp_mdl_dif_p, c_lgrd_amp_mdl_dif_tra);
        if (amp_mdl_dif_i != 0)
            amp_mdl_dif_i = Ramp_Toward_S16(0, amp_mdl_dif_i, c_lgrd_amp_mdl_dif_tra << 3);
        amp_mdl_dif = Sat_Add_S16(amp_mdl_dif_p, amp_mdl_dif_i >> 3);
    } else if (TST(rst, 3) || !TST(close, 14)) {
        amp_mdl_dif_p = 0;
        amp_mdl_dif_i = 0;
        amp_mdl_dif = 0;
    } else {
        if (!TST(rst, 4)) {
            amp_mdl_dif_i = Clamp_S16(Sat_Add_S16(amp_mdl_dif_i, Scale_By_TSegAv(c_amp_i_1, maf_mdl_dif, 12)),
                                      c_amp_mdl_dif_i_min, c_amp_mdl_dif_i_max);
            amp_mdl_dif_p = Mul_Shift_S16(maf_mdl_dif, c_amp_p_1, 12);
        } else {
            amp_mdl_dif_p = 0;
        }
        amp_mdl_dif = Sat_Add_S16(amp_mdl_dif_p, amp_mdl_dif_i >> 3);
    }
    amp_mdl = Sat_Add_S16_v2(amp, amp_mdl_dif);
}

void ReducedArea_Adapt(void)
{
    int d, v;

    if (TST(rst, 1)) {
        ar_red_ad_add = 0;
        ar_red_ad_fac = 0;
        return;
    }
    if (TST(rst, 2) || TST(rst, 14))
        return;
    if (TST(lv_ct, 0)) {                        /* idle: additive */
        if (n_32 <= c_n_ar_red_ad_add_min || n_32 >= c_n_ar_red_ad_add_max || pq >= c_pq_ar_red_ad_add_max)
            return;
        d = Read_MD_Signed(ar_red_dif_i_rel_mmv, c_crlc_ar_red_ad_add);
        v = Clamp_S16(Sat_Add_S16(Mul_Q15_Sat_Signed(d, ar_red_bas), ar_red_ad_add), c_ar_red_ad_add_min,
                      c_ar_red_ad_add_max);
        if (v == ar_red_ad_add)
            return;
        ar_red_ad_add = v;
    } else {                                    /* part load: the factor */
        if (n_32 <= c_n_ar_red_ad_fac_min || n_32 >= c_n_ar_red_ad_fac_max || pq <= c_pq_ar_red_ad_fac_min ||
            pq >= c_pq_ar_red_ad_fac_max)
            return;
        d = Read_MD_Signed(ar_red_dif_i_rel_mmv, c_crlc_ar_red_ad_fac);
        v = Clamp_S16(Sat_Add_S16(d, ar_red_ad_fac), c_ar_red_ad_fac_min, c_ar_red_ad_fac_max);
        if (v == ar_red_ad_fac)
            return;
        ar_red_ad_fac = v;
    }
    ar_red_dif_i_rel = Sat_Sub_S16(ar_red_dif_i_rel, d);
}

void Calc_HFM_TimeConst(void)
{
    unsigned r;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh_t_1_hfm), maf_kgh);
    r = Div_Frac_U16_Q16(t_seg_av >> 1, Get_IP_Word_2D_Table(CAL_AT(ip_t_1_hfm__maf_kgh)));
    W(lv_maf_cc96) = r;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_t_seg_t_1_ratio_crlc_hfm), r);
    W(lv_maf_cca0) = Get_IP_Word_2D_Table(CAL_AT(ip_crlc_hfm__t_seg_t_1_ratio));
    W(lv_maf_cca2) = 0;
    W(lv_maf_cca4) = 0;
    if (TST(close, 14)) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__ar_red), n_32);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_pq__ar_red), pq);
        W(lv_maf_cca2) = Get_IP_Word_3D_Table(CAL_AT(ip_ar_red_p_rel_1__n__pq));
        W(lv_maf_cca4) = Get_IP_Word_3D_Table(CAL_AT(ip_ar_red_i_rel_1__n__pq));
    }
}

void Calc_AMP_Mdl_Dif_I(void)
{
    amp_mdl_dif_i_mmv = Interp_S16(amp_mdl_dif_i_mmv, amp_mdl_dif_i >> 3, (unsigned)c_crlc_amp_mdl_dif_i_mmv << 8);
    if (!TST(rst, 14)) {
        W(g_cc9e) = ar_red_dif_i_rel;
        ar_red_dif_i_rel_mmv = Interp_S16(ar_red_dif_i_rel_mmv, ar_red_dif_i_rel,
                                          (unsigned)c_crlc_ar_red_dif_i_rel_mmv << 8);
    } else if (ar_red_dif_i_rel > 0) {
        ar_red_dif_i_rel_mmv = Interp_S16(ar_red_dif_i_rel_mmv, SW(g_cc9e), (unsigned)c_crlc_ar_red_dif_i_rel_mmv << 8);
    } else {
        ar_red_dif_i_rel_mmv = 0;
    }
}
