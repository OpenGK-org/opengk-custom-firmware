/*
 * Volumetric efficiency correction (intake/coolant temperature against
 * the standard cylinder temperature, filtered; offset and slope over
 * speed, valve overlap and pressure adaptation) and the pressure-up
 * threshold; the upstream sensor's readiness flags (lsh_up_ready,
 * lv_dly_ls_ready, lv_t_min_ls).
 * Replaces vol.a66. Three are pointer-table targets; callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/ar/ar.h"
#include "asw/asw.h"
#include "asw/maf/maf.h"
#include "bits.h"

void Set_lv_t_min_ls(void) __asm__("SET_LV_T_MIN_LS");
void LS_Up_Ready_Task(void) __asm__("LS_UP_READY_TASK");
void Check_LSH_Up_Ready(void) __asm__("CHECK_LSH_UP_READY");

#define close flags_fd40
#define amp_rst lv_amp_ad_rst

void Set_lv_t_min_ls(void)
{
    PUTFLAG(1, lv_t_min_ls);
}

void LS_Up_Ready_Task(void)
{
    if (FLAG(lsh_up_ready)) {
        ZS_U16(tmr_ls_up_carrier) = 1;
        PUTFLAG(1, lv_dly_ls_ready);
    } else {
        ZS_U16(tmr_ls_ready) = 0x0A;
    }
}

void Check_LSH_Up_Ready(void)
{
    if (lsh_up_bank_1_v_efc_lsh_up > c_v_lsh_up_ls_ready)
        PUTFLAG(1, lsh_up_ready);
    ZS_U16(tmr_lsh_up_ready) = FLAG(lsh_up_ready) ? 0 : 1;
}

void Reset_eff_vol_slop(void)
{
    PUTFLAG(1, lv_maf_ctl);
    eff_vol_slop = 0;
    eff_vol_ofs = 0;
    eff_vol_cor = 0;
    eff_vol_cor_mmv = 0;
    prs_up_thr_max = 0;
    PUTFLAG(0, lv_ar_red_ctl_rst);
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

    if (FLAG(lv_err_tps_det) || FLAG(lv_tps_plaus_err) || FLAG(lv_isapwm_lih_act)) {
        _putbit(1, amp_rst, 3);
        _putbit(1, amp_rst, 4);
        _putbit(1, amp_rst, 2);
        PUTFLAG(1, lv_ar_red_ctl_rst);
        _putbit(1, amp_rst, 0);
        _putbit(1, amp_rst, 6);
    } else {
        _putbit(0, amp_rst, 3);
        _putbit(0, amp_rst, 4);
        _putbit(0, amp_rst, 2);
        PUTFLAG(0, lv_ar_red_ctl_rst);
        _putbit(FLAG(lv_err_maf_tps_ratio_2), amp_rst, 6);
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

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_eff_vol), n_eng);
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
    Reset_ar_red_bas_thr();
    Calc_AMP_Mdl_Dif_I();
}
