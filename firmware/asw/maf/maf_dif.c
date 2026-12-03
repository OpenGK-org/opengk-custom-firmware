/*
 * The air mass difference diagnosis in catalyst heating (DTC 0D108H): at
 * steady conditions the set point's difference to the measured air mass
 * and to the intake model, integrated (32 bits, within +-1F3FE0CH) until
 * enough segments, against limits by their count; its readiness monitor
 * (state_rbm_maf_dif_ch, rate_rbm_maf_dif_ch); the torque loss of the
 * cooling fan, ramped (tq_loss_ecf); and the ignition-off reset of the
 * engine state and the adaptations (Diag_MAF_TPS_Ratio_d1be). Replaces
 * maf_dif.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TQ_Loss_ECF(void) __asm__("CALC_TQ_LOSS_ECF");
void Diag_DTC_dd108(void) __asm__("DIAG_DTC_DD108");
void Diag_MAF_Dif_CH(void) __asm__("DIAG_MAF_DIF_CH");
void Set_state_rbm_maf_dif_ch_204(void) __asm__("SET_STATE_RBM_MAF_DIF_CH_204");
void ClrBits_state_rbm_maf_dif_ch_20a(void) __asm__("CLRBITS_STATE_RBM_MAF_DIF_CH_20A");
void Calc_RBM_MAF_Dif_CH(void) __asm__("CALC_RBM_MAF_DIF_CH");
void Diag_MAF_TPS_Ratio_d1be(void) __asm__("DIAG_MAF_TPS_RATIO_D1BE");

void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
#define X(n, s) void n(void) __asm__(s);
X(AcComp_AccIn_Reset, "ACCOMP_ACCIN_RESET")
X(Acq_TOIL, "ACQ_TOIL")
X(Calc_Cat_Eff_Ratio, "CALC_CAT_EFF_RATIO")
X(Calc_Eff_SCC_Av, "CALC_EFF_SCC_AV")
X(Calc_FSD_OBD2_Ratio, "CALC_FSD_OBD2_RATIO")
X(Calc_Fmy_Count, "CALC_FMY_COUNT")
X(Calc_LS_Down_OBD2_PUC, "CALC_LS_DOWN_OBD2_PUC")
X(Calc_TI_Hom_Base, "CALC_TI_HOM_BASE")
X(Calc_prs_ex, "CALC_PRS_EX")
X(ClrBits_lv_carb_err_0ba, "CLRBITS_LV_CARB_ERR_0BA")
X(ClrBits_lv_ch_060, "CLRBITS_LV_CH_060")
X(ClrBits_lv_dc_rbm_5d0, "CLRBITS_LV_DC_RBM_5D0")
X(Clr_Out_AJ, "CLR_OUT_AJ")
X(Diag_DTC_dd23c, "DIAG_DTC_DD23C")
X(IVVT_Reset_CamSp, "IVVT_RESET_CAMSP")
X(Init_Fault_Table_1, "INIT_FAULT_TABLE_1")
X(Init_Knock_State, "INIT_KNOCK_STATE")
X(Init_Misfire_Counters, "INIT_MISFIRE_COUNTERS")
X(OBD_Readiness_DTC, "OBD_READINESS_DTC")
X(Reset_Dc534_d9a, "RESET_DC534_D9A")
X(Reset_Dc744_92e, "RESET_DC744_92E")
X(Reset_Dcdc2_eb0, "RESET_DCDC2_EB0")
X(Reset_Df627_d54, "RESET_DF627_D54")
X(Reset_LS_State_Group_1, "RESET_LS_STATE_GROUP_1")
X(Reset_WallFilm_TI, "RESET_WALLFILM_TI")
X(Reset_iga_er_ad_add_b4a, "RESET_IGA_ER_AD_ADD_B4A")
X(Reset_lv_ch_294, "RESET_LV_CH_294")
X(Reset_mpl_iga_act_c8a, "RESET_MPL_IGA_ACT_C8A")
X(Reset_sum_maf_tps_plaus_diag_2_9f0, "RESET_SUM_MAF_TPS_PLAUS_DIAG_2_9F0")
X(Reset_ti_ch_9f0, "RESET_TI_CH_9F0")
X(Reset_ti_er_ad_f4a, "RESET_TI_ER_AD_F4A")
X(Reset_tq_msr_int_306, "RESET_TQ_MSR_INT_306")
X(Set__t_ast_obd_ee2, "SET__T_AST_OBD_EE2")
X(Set_lv_maf_puls, "SET_LV_MAF_PULS")
X(Tail_f0b7bc8_bf8, "TAIL_F0B7BC8_BF8")
#undef X

#define TST(w, n) (((w) & (1U << (n))) != 0)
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
    m = multipied_r12_r13_UGT_r14_rets_r4((unsigned char)Read_Byte_Far(CAL_AT(id_pow_loss_ecf)), 0x17DF, n_C93C);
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
    DTC_Update_Immediate(0xD108, 0x5286);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 4);
    if (B(dtc_done_maf_dif_ch) & 0x20)
        W(dtc_grp_maf_dif) &= 0xFFEF;
}

void Diag_DTC_dd108(void)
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
    tq = Mul_S16_Q23(Get_IP_Word_3D_Table_DWord_XWord_YByte(IP3D(0x5212), n_32, tqi_req_tra) + 0x8000U,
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

void Set_state_rbm_maf_dif_ch_204(void)
{
    state_rbm_maf_dif_ch = 0;
}

void ClrBits_state_rbm_maf_dif_ch_20a(void)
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

void Diag_MAF_TPS_Ratio_d1be(void)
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
    Tail_f0b7bc8_bf8();
    maf_word = 0;
    maf_kgh = 0;
    Set_lv_maf_puls();
    Init_Knock_State();
    Calc_TI_Hom_Base();
    Reset_Df627_d54();
    if (TST(lv_conf_mis, 2))
        W(t_mis_min_pu) = 0;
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
    Reset_lv_ch_294();
    Reset_ti_ch_9f0();
    ClrBits_lv_carb_err_0ba();
    Reset_Dc534_d9a();
    Reset_ti_er_ad_f4a();
    Reset_iga_er_ad_add_b4a();
    ClrBits_lv_ch_060();
    Reset_mpl_iga_act_c8a();
    Calc_Eff_SCC_Av();
    Reset_tq_msr_int_306();
    if (conf_diagcp != 0) {
        if (!TST(state_out_req, 9))
            W(lv_maf_f9da) = (unsigned)(((unsigned long)W(maf_pwm_base) * 0x20C) >> 16);
        _putbit(0, lv_err_maf_tps_ratio_2, 5);
        state_diagcp = 0x0D;
        t_diagcp = 0;
        t_pl_diagcp = 0;
        W(state_diagcp_F978) = 0;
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
    if (!TST(can_fd58, 9)) {
        Calc_LS_Down_OBD2_PUC();
        Diag_DTC_dd23c();
        Calc_Cat_Eff_Ratio();
        if (TST(lv_conf_mis, 2)) {
            _putbit(0, lv_er_carb_b4, 3);
            B(diag_c4ab) = mis_b4_obd_ctr;
            Init_Misfire_Counters();
        }
        Init_Fault_Table_1();
        OBD_Readiness_DTC();
        Calc_Fmy_Count();
        _putbit(0, lv_pl, 11);
        DTC_Update_Immediate(0xD1BE, 0x53A4);
        _putbit(TST(dtc_status_work, 6), lv_lam_lim_1_err, 1);
        if (B(g_d1c8) & 0x20)
            W(diag_f864) &= 0xFFFD;
    }
    W(t_tia_tco_diag) = 0;
    Reset_LS_State_Group_1();
    Calc_FSD_OBD2_Ratio();
    Reset_WallFilm_TI();
    Reset_Dcdc2_eb0();
    IVVT_Reset_CamSp();
    Acq_TOIL();
    Reset_sum_maf_tps_plaus_diag_2_9f0();
    ClrBits_lv_dc_rbm_5d0();
    Reset_Dc744_92e();
    Set__t_ast_obd_ee2();
}
