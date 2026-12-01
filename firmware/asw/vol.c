/*
 * Volumetric efficiency correction (intake/coolant temperature against
 * the standard cylinder temperature, filtered; offset and slope over
 * speed, valve overlap and pressure adaptation) and the pressure-up
 * threshold; the purge-close flags of the downstream sensor readiness.
 * Replaces vol.a66. Three are pointer-table targets; callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void SetBits_lv_cp_set_close_508(void) __asm__("SETBITS_LV_CP_SET_CLOSE_508");
void Set_lv_cp_set_close_d050(void) __asm__("SET_LV_CP_SET_CLOSE_D050");
void Set_lv_cp_set_close_d052(void) __asm__("SET_LV_CP_SET_CLOSE_D052");
void Reset_eff_vol_slop_540(void) __asm__("RESET_EFF_VOL_SLOP_540");
void Calc_Prs_Up_Thr(void) __asm__("CALC_PRS_UP_THR");
void Reset_ar_red_bas_thr_530(void) __asm__("RESET_AR_RED_BAS_THR_530");
void Calc_AMP_Mdl_Dif_I(void) __asm__("CALC_AMP_MDL_DIF_I");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define close lv_cp_set_close
#define amp_rst lv_amp_ad_rst

void SetBits_lv_cp_set_close_508(void)
{
    _putbit(1, close, 12);
}

void Set_lv_cp_set_close_d050(void)
{
    if (TST(close, 13)) {
        ZS_U16(lv_cp_f95a) = 1;
        _putbit(1, close, 11);
    } else {
        ZS_U16(lv_cp_f958) = 0x0A;
    }
}

void Set_lv_cp_set_close_d052(void)
{
    if (lsh_up_bank_1_v_efc_lsh_up > c_v_lsh_up_ls_ready)
        _putbit(1, close, 13);
    ZS_U16(lv_cp_f98c) = TST(close, 13) ? 0 : 1;
}

void Reset_eff_vol_slop_540(void)
{
    _putbit(1, close, 14);
    eff_vol_slop = 0;
    eff_vol_ofs = 0;
    eff_vol_cor = 0;
    eff_vol_cor_mmv = 0;
    prs_up_thr_max = 0;
    _putbit(0, close, 15);
    _putbit(0, amp_rst, 0);
    _putbit(0, amp_rst, 1);
    _putbit(0, amp_rst, 2);
    _putbit(0, amp_rst, 3);
    _putbit(0, amp_rst, 4);
    _putbit(0, amp_rst, 5);
    _putbit(0, amp_rst, 6);
}

void Calc_Prs_Up_Thr(void)
{
    int t;
    unsigned ofs, slop, std, ref;

    if (TST(lv_err_tps_det, 4) || TST(lv_cam_err, 1) || TST(lv_cat_diag_inh_1, 15)) {
        _putbit(1, amp_rst, 3);
        _putbit(1, amp_rst, 4);
        _putbit(1, amp_rst, 2);
        _putbit(1, close, 15);
        _putbit(1, amp_rst, 0);
        _putbit(1, amp_rst, 6);
    } else {
        _putbit(0, amp_rst, 3);
        _putbit(0, amp_rst, 4);
        _putbit(0, amp_rst, 2);
        _putbit(0, close, 15);
        _putbit(TST(lv_err_maf_tps_ratio_2, 0), amp_rst, 6);
        _putbit(tps_grd_sam > c_tps_grd_ctl_stop_max || tps_grd_sam < c_tps_grd_ctl_stop_min, amp_rst, 0);
    }

    /* the cylinder temperature: standard plus the intake and coolant terms */
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__eff_vol_cor), n_32);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_maf__eff_vol_cor), maf_word);
    std = (unsigned)c_tcyl_stnd + 300;
    t = Read_MD_Signed((int)tia - c_tia_stnd, Get_IP_Byte_3D_Table(CAL_AT(ip_eff_tia_fac__n_32__maf)));
    t += Read_MD_Signed((int)tco - c_tco_stnd, Get_IP_Byte_3D_Table(CAL_AT(ip_eff_tco_fac__n_32__maf)));
    t += (int)std;
    if (t <= 0)
        t = 0;
    eff_vol_cor = Div_Frac_U16_Q16(std << 4, (unsigned)t << 5);
    if (eff_vol_cor_mmv != 0) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__crlc_eff_vol_cor), n_32);
        eff_vol_cor_mmv = Interp_U16(eff_vol_cor_mmv, eff_vol_cor,
                                     (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_crlc_eff_vol_cor__n_32)) << 8);
    } else {
        eff_vol_cor_mmv = eff_vol_cor;
    }

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_eff_vol), n_C93C);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_vo__eff_vol), vo);
    ofs = Get_IP_Word_3D_Table(CAL_AT(ip_eff_vol_ofs__n__vo));
    slop = Get_IP_Word_3D_Table(CAL_AT(ip_eff_vol_slop__n__vo));
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_amp_ad__eff_vol_amp), amp_ad);
    {
        unsigned s = Get_IP_Word_2D_Table(CAL_AT(ip_eff_vol_slop_amp__amp_ad));

        eff_vol_slop = Mul_Q15_Sat(Mul_Q15_Sat(slop, eff_vol_cor_mmv), s);
    }
    eff_vol_ofs = Mul_Q15_Sat(ofs, Get_IP_Word_2D_Table(CAL_AT(ip_eff_vol_ofs_amp__amp_ad)));

    ref = lc_amp_inp_ena != 0 ? amp_mdl : amp;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_thr_ip_amp_dec), maf_thr);
    prs_up_thr = ref - Get_IP_Word_2D_Table(CAL_AT(ip_amp_dec));
    prs_up_thr_max = prs_up_thr;
    Reset_ar_red_bas_thr_530();
    Calc_AMP_Mdl_Dif_I();
}
