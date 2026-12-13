/*
 * The air mass difference diagnosis in catalyst heating (DTC 0D108H): at
 * steady conditions the set point's difference to the measured air mass
 * and to the intake model, integrated (32 bits, within +-1F3FE0CH) until
 * enough segments, against limits by their count; its readiness monitor
 * (state_rbm_maf_dif_ch, rate_rbm_maf_dif_ch); the torque loss of the
 * cooling fan, ramped (tq_loss_ecf); and the ignition-off reset of the
 * engine state and the adaptations (Reset_Eng_State). Replaces
 * maf_dif.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cat/cat.h"
#include "asw/comm/comm.h"
#include "asw/conf/conf.h"
#include "asw/dtc/dtc.h"
#include "asw/iga/iga.h"
#include "asw/ivvt/ivvt.h"
#include "asw/knk/knk.h"
#include "asw/lamb/lamb.h"
#include "asw/maf/maf.h"
#include "asw/mis/mis.h"
#include "asw/scc/scc.h"
#include "asw/ti/ti.h"
#include "asw/tipr/tipr.h"
#include "asw/toil/toil.h"
#include "asw/tooth/tooth.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/vls/vls.h"
#include "asw/work/work.h"
#include "bits.h"

#define cdn lv_cdn_diag_maf_dif_ch_int
#define B(n) ZS_U8(n)
#define W(n) ZS_U16(n)
#define MAF_SP_Z ((unsigned *)maf_sp_z0__addr)           /* z0..z3 */
#define N_GRD_Z ((signed char *)n_grd_z0__addr)
#define INT_LIM 0x01F3FE0CL

void Calc_TQ_Loss_ECF(void)
{
    unsigned m;
    int t;

    if (n_32 <= c_n_min_tq_loss_ecf) {
        tq_loss_ecf = 0;
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_state_cfa), state_cfa);
    m = MulDiv_U16_Round_Sat((unsigned char)Read_Byte_Far(CAL_AT(id_pow_loss_ecf)), 0x17DF, n_eng);
    if (m > 0x7FFF)
        m = 0x7FFF;
    t = -(int)m;
    /* towards it by at most c_lgrd_tq_loss_ecf a call */
    if (t < tq_loss_ecf) {
        if ((int)((unsigned)tq_loss_ecf - (unsigned)t) > c_lgrd_tq_loss_ecf)
            tq_loss_ecf -= c_lgrd_tq_loss_ecf;
        else
            tq_loss_ecf = t;
    } else if ((int)((unsigned)t - (unsigned)tq_loss_ecf) > c_lgrd_tq_loss_ecf) {
        tq_loss_ecf += c_lgrd_tq_loss_ecf;
    } else {
        tq_loss_ecf = t;
    }
}

static void dtc_d108(void)
{
    DTC_Update_Immediate(dtc_rec_maf_dif_ch__addr, DTC_DESC(DTC_ID_MAF_DIF_CH));
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 4);
    if (B(dtc_done_maf_dif_ch) & 0x20)
        W(dtc_ncpl_0_) &= 0xFFEF;
}

void Diag_DTC_MAF_Dif_Ch(void)
{
    B(dtc_test_result) = 0;
    dtc_d108();
}

/* the integral of a difference, within +-1F3FE0CH */
static long integrate(long i, int d)
{
    if (i >= INT_LIM)
        return INT_LIM;
    if (i <= -INT_LIM)
        return -INT_LIM;
    return Sat_Add_S32(i, d);
}

static unsigned uabs(int x)
{
    return x < 0 ? -(unsigned)x : (unsigned)x;
}

/* a limit by the segment count, x 400H */
static long limit(unsigned t)
{
    return (long)(int)(Get_IP_Word_2D_Table_DWord_YWord(IP2D(t), nr_seg_ctr_maf_dif_diag_ch_2) + 0x8000U) * 0x400;
}

void Diag_MAF_Dif_CH(void)
{
    int tq;

    MAF_SP_Z[3] = MAF_SP_Z[2];
    MAF_SP_Z[2] = MAF_SP_Z[1];
    MAF_SP_Z[1] = MAF_SP_Z[0];
    MAF_SP_Z[0] = maf_sp;
    N_GRD_Z[3] = N_GRD_Z[2];
    N_GRD_Z[2] = N_GRD_Z[1];
    N_GRD_Z[1] = N_GRD_Z[0];
    N_GRD_Z[0] = n_grd;
    if (!TST(lv_pl, 9)) {
        _putbit(0, cdn, 7);
        goto out;
    }
    if (!TST(cdn, 10)) {                        /* the first call: from 0 */
        _putbit(0, cdn, 7);
        _putbit(0, cdn, 6);
        _putbit(0, cdn, 8);
        err_sym_maf_dif_diag_ch_int = 0;
        maf_dif_diag_ch_1 = 0;
        maf_dif_diag_ch_int_1 = 0;
        maf_dif_diag_ch_2 = 0;
        maf_dif_diag_ch_int_2 = 0;
        maf_sp_grd_diag_ch = 0;
        n_grd_diag_ch = 0;
        nr_seg_ctr_maf_dif_diag_ch_1 = 0;
        nr_seg_ctr_maf_dif_diag_ch_2 = 0;
        goto out;
    }
    if (TST(lv_err_tps_det, 4) || TST(lv_cam_err, 1) || TST(lv_cam_err, 10) || TST(lv_cam_err, 12) ||
        TST(lv_cps_err, 5) || TST(lv_dur_igc_0_err, 13) || TST(lv_dur_igc_0_err, 14) || TST(lv_amp_ad_rst, 11) ||
        TST(lv_cam_err, 3) || TST(lv_cps_err, 6) || TST(lv_lam_lim_1_err, 7) || amp < c_amp_min_cssm ||
        TST(state_lam_ctl, 0)) {
        _putbit(1, cdn, 6);
        _putbit(0, cdn, 7);
        goto out;
    }
    if (TST(cdn, 8) || !TST(lv_ch, 3) || TST(abs_def, 2)) {
        _putbit(0, cdn, 7);
        goto out;
    }
    _putbit(1, cdn, 7);
    maf_sp_grd_diag_ch = (int)Sat_Sub_S16_v2(maf_sp, MAF_SP_Z[3]) >> 2;
    maf_mes_fil_dif_diag_ch = Sat_Sub_S16_v2(maf_mes_fil, W(maf_mes_fil_z));
    maf_im_mdl_dif_diag_ch = Sat_Sub_S16_v2(maf_im_mdl, W(maf_im_mdl_z));
    n_grd_diag_ch = Sat_Sub_S16(n_grd, N_GRD_Z[3]) >> 2;
    tq = Mul_S16_Q23(Get_IP_Word_3D_Table_DWord_XWord_YByte(IP3D(ip3d_tq_add_ch_is_2__near), n_32, tqi_req_tra) + 0x8000U,
                     (unsigned)fac_ch_red << 2);
    tq = Sat_Sub_S16(tq, c_tq_add_ch_diag_hys);

    /* steady: no set point rise, gradient and speed difference within
       their windows, less torque than catalyst heating adds */
    if (Sat_Sub_S16_Min(maf_sp_grd_diag_ch, c_maf_sp_grd_diag_ch) > 0 || n_grd_diag_ch <= c_n_grd_diag_ch_min ||
        n_grd_diag_ch >= c_n_grd_diag_ch_max || n_dif <= c_n_dif_diag_ch_min || n_dif >= c_n_dif_diag_ch_max ||
        tq >= tq_add_ch) {
        nr_seg_ctr_maf_dif_diag_ch_1 = 0;
    } else if (nr_seg_ctr_maf_dif_diag_ch_1 < c_nr_seg_ctr_maf_dif_diag_ch ||
               uabs(maf_mes_fil_dif_diag_ch) > c_maf_mes_fil_dif_diag_ch ||
               uabs(maf_im_mdl_dif_diag_ch) > c_maf_im_mdl_dif_diag_ch) {
        nr_seg_ctr_maf_dif_diag_ch_1++;
    } else {
        maf_dif_diag_ch_1 = Sat_Sub_S16_v2(maf_sp, maf_mes_fil);
        maf_dif_diag_ch_2 = Sat_Sub_S16_v2(maf_sp, maf_im_mdl);
        if (maf_dif_diag_ch_1 > c_maf_dif_diag_ch_1 && maf_dif_diag_ch_2 > c_maf_dif_diag_ch_2) {
            maf_dif_diag_ch_int_1 = integrate(maf_dif_diag_ch_int_1, maf_dif_diag_ch_1);
            maf_dif_diag_ch_int_2 = integrate(maf_dif_diag_ch_int_2, maf_dif_diag_ch_2);
            if (nr_seg_ctr_maf_dif_diag_ch_2 < 0xFFFF)
                nr_seg_ctr_maf_dif_diag_ch_2++;
            else
                nr_seg_ctr_maf_dif_diag_ch_2 = 0xFFFF;
        }
    }
    if (nr_seg_ctr_maf_dif_diag_ch_2 > c_nr_seg_ast_maf_dif_diag_ch) {
        long a = limit(0x5202), b = limit(0x520A);

        if (a < maf_dif_diag_ch_int_1 && b < maf_dif_diag_ch_int_2) {
            B(dtc_test_result) = 2;
            err_sym_maf_dif_diag_ch_int = 8;
        } else {
            B(dtc_test_result) = 0;
            err_sym_maf_dif_diag_ch_int = 0;
        }
        dtc_d108();
        _putbit(1, cdn, 8);
    }
out:
    _putbit(TST(lv_pl, 9), cdn, 10);
    _putbit(TST(lv_ch, 3), cdn, 9);
    W(maf_mes_fil_z) = maf_mes_fil;
    W(maf_im_mdl_z) = maf_im_mdl;
}

void Set_state_rbm_maf_dif_ch(void)
{
    state_rbm_maf_dif_ch = 0;
}

void ClrBits_state_rbm_maf_dif_ch(void)
{
    state_rbm_maf_dif_ch &= 0xFD;
}

void Calc_RBM_MAF_Dif_CH(void)
{
    unsigned long r;

    if (!TST(obd_sf, 13))
        return;
    if (!(state_rbm_maf_dif_ch & 1) && TST(cdn, 8))
        state_rbm_maf_dif_ch |= 1;
    if (!(state_rbm_maf_dif_ch & 2) && TST(cdn, 6))
        state_rbm_maf_dif_ch |= 2;
    if (!(state_rbm_maf_dif_ch & 4) && t_ast > 100 && TST(lv_ch, 3))
        state_rbm_maf_dif_ch |= 4;
    r = Div_U32_U16_Round32((unsigned long)ctr_comp_rbm_maf_dif_ch << 16, ctr_cdn_rbm_maf_dif_ch) >> 3;
    rate_rbm_maf_dif_ch = r < 0xFFFF ? (unsigned)r : 0xFFFF;
}

void Reset_Eng_State(void)
{
    if (TST(lv_pl, 7)) {
        _putbit(0, lv_pl, 7);
        _putbit(0, lv_maf_trim, 5);
        tco_rest = 0xFF;
        _putbit(1, lv_maf_trim, 6);
    }
    _putbit(0, lv_pl, 5);
    _putbit(0, lv_pl, 2);
    _putbit(0, lv_pl, 1);
    _putbit(0, lv_pl, 0);
    _putbit(0, cdn, 14);
    _putbit(0, lv_pl, 4);
    _putbit(1, cdn, 11);
    W(ctr_bol_st) = 0;
    _putbit(1, lv_pl, 8);
    eng_state = 0;
    eng_state_marker = 0x8000;
    _putbit(0, lv_pl, 9);
    Calc_prs_ex();
    _putbit(0, lv_pl, 6);
    Call_Calc_N_Grd();
    maf_word = 0;
    maf_kgh = 0;
    Set_lv_maf_puls();
    Init_Knock_State();
    Calc_TI_Hom_Base();
    Reset_Cam_Diag();
    if (TST(lv_conf_mis, 2))
        W(tmr_mis_min_pu) = 0;
    B(state_fuel_req) &= 0xFD;
    if (B(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
    _putbit(0, cdn, 13);
    Reset_lv_ch();
    Reset_ti_ch_9f0();
    ClrBits_lv_carb_err();
    Reset_ER_Std_Av();
    Reset_ti_er_ad();
    Reset_iga_er_ad_add();
    ClrBits_lv_ch();
    Reset_mpl_iga_act();
    Calc_Eff_SCC_Av();
    Reset_tq_msr_int();
    if (conf_diagcp != 0) {
        if (!TST(state_out_req, 9))
            W(maf_pwm_cmp) = (unsigned)(((unsigned long)W(maf_pwm_base) * 0x20C) >> 16);
        _putbit(0, lv_err_maf_tps_ratio_2, 5);
        state_diagcp = 0x0D;
        t_diagcp = 0;
        t_pl_diagcp = 0;
        W(tmr_step_diagcp) = 0;
        _putbit(0, lv_err_maf_tps_ratio_2, 6);
        _putbit(0, lv_err_maf_tps_ratio_2, 7);
        _putbit(0, lv_err_maf_tps_ratio_2, 8);
        _putbit(0, lv_err_maf_tps_ratio_2, 9);
        _putbit(0, lv_act_diagcps, 3);
        _putbit(0, lv_err_maf_tps_ratio_2, 10);
    }
    AcComp_AccIn_Reset();
    Clr_Out_AJ();
    t_ast = 0;
    if (!TST(lv_ecu_stat, 9)) {
        Calc_LS_Down_OBD2_PUC();
        Diag_DTC_P0140();
        Calc_Cat_Eff_Ratio();
        if (TST(lv_conf_mis, 2)) {
            _putbit(0, lv_er_carb_b4, 3);
            B(mis_b4_obd_ctr_save) = mis_b4_obd_ctr;
            Init_Misfire_Counters();
        }
        Init_Fault_Table_1();
        OBD_Readiness_DTC();
        Calc_Fmy_Count();
        _putbit(0, lv_pl, 11);
        DTC_Update_Immediate(dtc_rec_tco_lam__addr, DTC_DESC(DTC_ID_TCO_LAM));
        _putbit(TST(dtc_status_work, 6), lv_lam_lim_1_err, 1);
        if (B(dtc_done_tco_lam) & 0x20)
            W(dtc_ncpl_1_) &= 0xFFFD;
    }
    W(tmr_tia_tco_diag) = 0;
    Reset_LS_State_Group_1();
    Calc_FSD_OBD2_Ratio();
    Reset_WallFilm_TI();
    Reset_Cam_Edge_Diag();
    IVVT_Reset_CamSp();
    Acq_TOIL();
    Reset_sum_maf_tps_plaus_diag_2();
    ClrBits_lv_dc_rbm();
    Reset_Ctr_Ad_Dyw();
    Reset_T_Ast_OBD();
}
