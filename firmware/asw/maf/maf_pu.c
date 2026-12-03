/*
 * The engine's power-up and part-load states (lv_pl bits 0-6,
 * lv_cdn_diag_maf_dif_ch_int bits 12-15, eng_state and eng_state_marker):
 * trailing throttle, the start (bit 4 until the speed and cycles of the
 * start tolerance are reached), part load (0), power up (1, its timer
 * t_pu against t_min_pu), power-up cut (2) and idle (cdn bit 14), with the
 * minimum speed for leaving idle (n_min_pl_cond), and the idle time t_is
 * at standstill. Replaces maf_pu.a66. lv_maf_f84f and lv_maf_cc5b are the
 * high bytes of maf_mmv_dif and maf_mmv. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void EngState_TrailThrottle(void) __asm__("ENGSTATE_TRAILTHROTTLE");
void Calc_MAF_Dif_CH_Cond(void) __asm__("CALC_MAF_DIF_CH_COND");
void Calc_t_pu(void) __asm__("CALC_T_PU");
void Calc_PL_State_FromVS(void) __asm__("CALC_PL_STATE_FROMVS");
void Calc_t_min_pu(void) __asm__("CALC_T_MIN_PU");

#define X(n, s) void n(void) __asm__(s);
X(AcComp_AccIn_Alt, "ACCOMP_ACCIN_ALT") X(AcComp_AccIn_Reset, "ACCOMP_ACCIN_RESET")
X(AcComp_StartCond, "ACCOMP_STARTCOND") X(Calc_AST_Enrich, "CALC_AST_ENRICH")
X(Calc_Ctr_Stop_FSD, "CALC_CTR_STOP_FSD") X(Calc_ER_Adapt_State, "CALC_ER_ADAPT_STATE")
X(Calc_FSD_Precond, "CALC_FSD_PRECOND") X(Calc_Fac_WF_VO, "CALC_FAC_WF_VO")
X(Calc_IGA_St, "CALC_IGA_ST") X(Calc_LSH_Up_Init, "CALC_LSH_UP_INIT")
X(Calc_Mis_Ctr_Voltage, "CALC_MIS_CTR_VOLTAGE") X(Calc_TIA_TCO_Plaus, "CALC_TIA_TCO_PLAUS")
X(Calc_Thermostat_Diag_State, "CALC_THERMOSTAT_DIAG_STATE") X(CanPurge_Reset_Gated, "CANPURGE_RESET_GATED")
X(CanPurge_SetAct, "CANPURGE_SETACT") X(CanPurge_Set_Close_4, "CANPURGE_SET_CLOSE_4")
X(CatHeat_Coord, "CATHEAT_COORD") X(DiagCP_Collect_Samples, "DIAGCP_COLLECT_SAMPLES")
X(DiagCP_Precond, "DIAGCP_PRECOND") X(Diag_DTC_dd1a2, "DIAG_DTC_DD1A2")
X(Diag_DTC_dd1da, "DIAG_DTC_DD1DA") X(IVVT_CamSp_Group, "IVVT_CAMSP_GROUP")
X(Init_TOil_Model, "INIT_TOIL_MODEL") X(Init_WF_SegCtr, "INIT_WF_SEGCTR")
X(LSH_Down_Heater_Start, "LSH_DOWN_HEATER_START") X(LS_Up_OBD2_Freq_Gated, "LS_UP_OBD2_FREQ_GATED")
X(Lookup_TI_AST_CP, "LOOKUP_TI_AST_CP") X(Nop_b60cc, "NOP_B60CC")
X(OBD_Readiness_Grp3, "OBD_READINESS_GRP3") X(Reset_Dc2d1_03a, "RESET_DC2D1_03A")
X(Reset_Dc33d_612, "RESET_DC33D_612") X(Reset_LS_State_Group_2, "RESET_LS_STATE_GROUP_2")
X(Reset_RBM_Soft, "RESET_RBM_SOFT") X(Reset_TI_CH, "RESET_TI_CH")
X(Reset_ctr_cold_st_3c2, "RESET_CTR_COLD_ST_3C2") X(Reset_lv_err_maf_tps_ratio_2_24e, "RESET_LV_ERR_MAF_TPS_RATIO_2_24E")
X(Reset_n_max_thd_49e, "RESET_N_MAX_THD_49E") X(Reset_sVar1_694, "RESET_SVAR1_694")
X(Reset_state_rbm_cam_dif_ivvt_in_654, "RESET_STATE_RBM_CAM_DIF_IVVT_IN_654")
X(Reset_state_rbm_ls_down_swt_ef0, "RESET_STATE_RBM_LS_DOWN_SWT_EF0")
X(Reset_state_rbm_lsh_down_obd2_0ac, "RESET_STATE_RBM_LSH_DOWN_OBD2_0AC")
X(Reset_state_rbm_lsh_up_obd2_864, "RESET_STATE_RBM_LSH_UP_OBD2_864")
X(Reset_state_rbm_tco_plaus_86a, "RESET_STATE_RBM_TCO_PLAUS_86A")
X(Reset_state_rbm_tco_stuck_04a, "RESET_STATE_RBM_TCO_STUCK_04A")
X(Reset_state_rbm_tco_stuck_rng_0e2, "RESET_STATE_RBM_TCO_STUCK_RNG_0E2")
X(Reset_state_rbm_th_det_746, "RESET_STATE_RBM_TH_DET_746")
X(Reset_state_rbm_tia_plaus_16e, "RESET_STATE_RBM_TIA_PLAUS_16E")
X(Reset_state_rbm_toil_stuck_374, "RESET_STATE_RBM_TOIL_STUCK_374")
X(Reset_state_rbm_vls_down_plaus_f8a, "RESET_STATE_RBM_VLS_DOWN_PLAUS_F8A")
X(Reset_state_rbm_vls_up_frq_5bc, "RESET_STATE_RBM_VLS_UP_FRQ_5BC")
X(Reset_state_rbm_vls_up_plaus_50e, "RESET_STATE_RBM_VLS_UP_PLAUS_50E")
X(Reset_toil_mes_max_diag_fca, "RESET_TOIL_MES_MAX_DIAG_FCA") X(Set_Df97e_702, "SET_DF97E_702")
X(Set_RBM_Cat_Diag_State, "SET_RBM_CAT_DIAG_STATE") X(Set_state_rbm_cps_mecha_34c, "SET_STATE_RBM_CPS_MECHA_34C")
X(Set_state_rbm_dtp_noise_2c2, "SET_STATE_RBM_DTP_NOISE_2C2")
X(Set_state_rbm_leak_large_46e, "SET_STATE_RBM_LEAK_LARGE_46E")
X(Set_state_rbm_leak_small_3d0, "SET_STATE_RBM_LEAK_SMALL_3D0")
X(Set_state_rbm_maf_dif_ch_204, "SET_STATE_RBM_MAF_DIF_CH_204") X(Set_ti_er_ad_f5c, "SET_TI_ER_AD_F5C")
X(Tail_Calc_N_SP_Add_Cat_b92, "TAIL_CALC_N_SP_ADD_CAT_B92")
X(UpdBits_lv_iga_tra_knk_ce6, "UPDBITS_LV_IGA_TRA_KNK_CE6") X(exhaust_gas_sub, "EXHAUST_GAS_SUB")
#undef X

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define n_min_pl_cond ZS_U8(n_min_pl_cond)

static void state(unsigned char s, unsigned marker)
{
    eng_state = s;
    eng_state_marker = marker;
}

void EngState_TrailThrottle(void)
{
    _putbit(1, lv_pl, 7);
    _putbit(0, cdn, 11);
    _putbit(1, lv_pl, 4);
    state(1, 0x4000);
    Calc_TIA_TCO_Plaus();
    Init_TOil_Model();
    Reset_toil_mes_max_diag_fca();
    if (tco < c_tco_min_puc_st) {
        ZS_U8(n_hys_pu) = c_n_hys_puc_st;
        ZS_U16(cycnr_hys_pu) = c_cycnr_hys_puc_st;
    } else {
        ZS_U8(n_hys_pu) = c_n_hys_max_puc;
        ZS_U16(cycnr_hys_pu) = c_cycnr_hys_puc;
    }
    Calc_AST_Enrich();
    DiagCP_Collect_Samples();
    DiagCP_Precond();
    CanPurge_Reset_Gated();
    CanPurge_SetAct();
    Diag_DTC_dd1da();
    Calc_FSD_Precond();
    exhaust_gas_sub();
    Reset_LS_State_Group_2();
    Reset_sVar1_694();
    Reset_TI_CH();
    Set_ti_er_ad_f5c();
    Reset_n_max_thd_49e();
    AcComp_StartCond();
    Reset_Dc33d_612();
}

/* below the start speed: back to the start */
static void stalled(unsigned marker)
{
    _putbit(1, lv_pl, 4);
    state(1, marker);
    _putbit(0, lv_pl, 9);
    ti_cast = 0;
    _putbit(0, lv_ast, 1);
    _putbit(0, lv_ast, 2);
    _putbit(0, lv_ast, 3);
    _putbit(0, lv_ast, 4);
    _putbit(0, cdn, 13);
    AcComp_AccIn_Reset();
}

/* cdn bit 13 also when bit 15; the result */
static int latch13(void)
{
    int b = TST(cdn, 13) || TST(cdn, 15);

    _putbit(b, cdn, 13);
    return b;
}

static void power_up(unsigned marker)
{
    _putbit(1, lv_pl, 1);
    eng_state = 4;
    Calc_t_min_pu();
    eng_state_marker = marker;
}

static void mis_reset(void)
{
    _putbit(0, lv_pl, 6);
    _putbit(1, lv_pl, 3);
    if (TST(lv_conf_mis, 2))
        ZS_U16(t_mis_min_pu) = 0;
}

/* the start finished (the speed and cycles of its tolerance reached) */
static void start_done(void)
{
    if (!TST(lv_ct, 0)) {
        _putbit(0, lv_pl, 4);
        _putbit(1, lv_pl, 0);
        state(3, 1);
    } else {
        _putbit(0, lv_pl, 4);
        _putbit(1, cdn, 14);
        state(2, 4);
    }
    _putbit(1, cdn, 12);
    _putbit(0, lv_pl, 8);
    _putbit(1, lv_pl, 9);
    if (!TST(lv_n_max_isa_err, 4))
        ZS_U16(t_tia_tco_diag) = c_t_tia_tco_diag;
    ZS_U8(tco_eng_start) = tco;
    cycnr_st_ast = 0;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_tal_kf_ti_kns), tia);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_ip_ti_deac_cast), tco);
    if (TST(lv_conf_mis, 10))
        ZS_U8(maf_as_base) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cast_at__tia__tco_st));
    else
        ZS_U8(maf_as_base) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cast__tia__tco_st));
    _putbit(1, lv_ast, 1);
    _putbit(1, lv_ast, 2);
    _putbit(1, lv_ast, 3);
    _putbit(1, lv_ast, 4);
    _putbit(0, lv_maf_trim, 6);
    _putbit(0, lv_pl, 7);
    ZS_U16(maf_wf_init) = 0;
    ZS_U16(t_max_rest) = c_t_max_rest;
    Init_WF_SegCtr();
    Calc_Fac_WF_VO();
    Reset_ctr_cold_st_3c2();
    Calc_LSH_Up_Init();
    LSH_Down_Heater_Start();
    CanPurge_Set_Close_4();
    Nop_b60cc();
    Lookup_TI_AST_CP();
    Calc_Ctr_Stop_FSD();
    Calc_Thermostat_Diag_State();
    Set_Df97e_702();
    CatHeat_Coord();
    Calc_ER_Adapt_State();
    Tail_Calc_N_SP_Add_Cat_b92();
    Reset_Dc2d1_03a();
    LS_Up_OBD2_Freq_Gated();
    AcComp_AccIn_Alt();
    if (!TST(obd_sf, 13)) {
        Set_RBM_Cat_Diag_State();
        Reset_lv_err_maf_tps_ratio_2_24e();
        Set_state_rbm_dtp_noise_2c2();
        Set_state_rbm_cps_mecha_34c();
        Set_state_rbm_leak_small_3d0();
        Set_state_rbm_leak_large_46e();
        Reset_state_rbm_lsh_up_obd2_864();
        Reset_state_rbm_lsh_down_obd2_0ac();
        Reset_state_rbm_cam_dif_ivvt_in_654();
        Reset_state_rbm_tco_stuck_04a();
        Reset_state_rbm_tco_stuck_rng_0e2();
        Reset_state_rbm_tco_plaus_86a();
        Reset_state_rbm_th_det_746();
        Reset_state_rbm_vls_up_plaus_50e();
        Reset_state_rbm_vls_up_frq_5bc();
        Reset_state_rbm_ls_down_swt_ef0();
        Reset_state_rbm_vls_down_plaus_f8a();
        Reset_state_rbm_toil_stuck_374();
        Set_state_rbm_maf_dif_ch_204();
        Reset_state_rbm_tia_plaus_16e();
        Reset_RBM_Soft();
    }
    OBD_Readiness_Grp3();
    IVVT_CamSp_Group();
    UpdBits_lv_iga_tra_knk_ce6();
    Diag_DTC_dd1a2();
    Calc_Mis_Ctr_Voltage();
}

void Calc_MAF_Dif_CH_Cond(void)
{
    int err = TST(lv_dur_igc_0_err, 13) || TST(lv_dur_igc_0_err, 14) || TST(lv_cam_err, 1) ||
              TST(lv_cam_err, 0);

    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_6), tco);
    if (TST(lv_conf_mis, 10)) {
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_tar_gc_ip_n_min_puc), tar_gc);
        if (err || TST(state_out_fault, 14))
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_accin_min_puc_at));
        else
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_min_puc_at__tco__tar_gc));
    } else {
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_gr_mt_ip_n_min_puc), gr_mt);
        if (err || TST(state_out_fault, 14))
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_accin_min_puc__tco__gr_mt));
        else
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_min_puc__tco__gr_mt));
    }
    if (err && n_min_pl_cond < c_n_min_puc_diag)
        n_min_pl_cond = c_n_min_puc_diag;

    if (TST(lv_pl, 0)) {                                        /* part load */
        if (n_32 < c_n_max_bol_st) {
            _putbit(0, lv_pl, 0);
            stalled(2);
            return;
        }
        if (!TST(lv_ct, 0))
            return;
        if (n_C93C < n_sp_is_max) {
            _putbit(0, lv_pl, 0);
            _putbit(1, cdn, 14);
            state(2, 0x20);
            return;
        }
        ZS_U16(maf_mmv_dif) = Sat_Sub_U16(maf_mmv, maf_word);
        Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_lm_gmw_s), n_32);
        if (TST(lv_err_tps_det, 7) && tco > c_tco_min_pu && ZS_U8(lv_maf_f84f) > c_maf_mmv_dif_min_pu &&
            Get_IP_Byte_2D_Table(CAL_AT(ip_maf_mmv_min_pu__n)) < ZS_U8(lv_maf_cc5b) &&
            (n_32 >= c_n_min_lgrd_pu || n_grd > c_n_grd_min_pu))
            _putbit(1, lv_pl, 6);
        _putbit(0, lv_pl, 0);
        _putbit(1, lv_pl, 5);
        power_up(0x400);
        return;
    }
    if (TST(lv_pl, 1)) {                                        /* power up */
        if (!TST(lv_ct, 0)) {
            _putbit(0, lv_pl, 1);
            _putbit(0, lv_pl, 5);
            _putbit(1, lv_pl, 0);
            state(3, 0x800);
            _putbit(0, lv_pl, 6);
            return;
        }
        latch13();
        if (n_C93C < n_sp_is_max) {
            _putbit(0, lv_pl, 1);
            _putbit(0, lv_pl, 5);
            _putbit(1, cdn, 14);
            state(2, 0x80);
            _putbit(0, lv_pl, 6);
            return;
        }
        if ((lam_bank_1_lam_up_lam_up_carrier & 8) != 0 ||
            (int)n_32 < (int)(ZS_U8(n_hys_pu) + n_min_pl_cond) ||
            (n_32 < c_n_max_inf && c_n_grd_min > n_grd) ||
            (!TST(lv_asr_act, 2) && t_pu <= c_t_max_pu) || t_pu <= t_min_pu) {
            _putbit(0, lv_pl, 6);
            return;
        }
        _putbit(0, lv_pl, 1);
        _putbit(1, lv_pl, 2);
        state(5, 0x100);
        ZS_U8(n_hys_pu) = c_n_hys_max_puc;
        ZS_U16(cycnr_hys_pu) = c_cycnr_hys_puc;
        if (TST(lv_conf_mis, 2))
            ZS_U16(t_mis_min_pu) = c_t_mis_min_puc;
        return;
    }
    if (TST(lv_pl, 2)) {                                        /* power-up cut */
        if (!TST(lv_ct, 0)) {
            _putbit(0, lv_pl, 2);
            _putbit(0, lv_pl, 5);
            _putbit(1, lv_pl, 0);
            state(3, 0x2000);
            mis_reset();
            return;
        }
        if (!latch13() && n_32 >= n_min_pl_cond)
            return;
        _putbit(0, lv_pl, 2);
        if (n_C93C >= n_sp_is_max) {
            power_up(0x200);
        } else {
            _putbit(0, lv_pl, 5);
            _putbit(1, cdn, 14);
            state(2, 0x1000);
        }
        mis_reset();
        return;
    }
    if (TST(cdn, 14)) {                                         /* idle */
        if (n_32 < c_n_max_bol_st) {
            _putbit(0, cdn, 14);
            stalled(8);
            return;
        }
        if (!TST(lv_ct, 0)) {
            _putbit(0, cdn, 14);
            _putbit(1, lv_pl, 0);
            state(3, 0x10);
            return;
        }
        if (n_C93C >= n_sp_is_max) {
            _putbit(0, cdn, 14);
            _putbit(1, lv_pl, 5);
            power_up(0x40);
            return;
        }
        if (TST(lv_pl, 3))
            latch13();
        return;
    }
    if (TST(lv_pl, 4)) {                                        /* start */
        Calc_IGA_St();
        if (ZS_U16(ctr_bol_st) != 0xFFFF)
            ZS_U16(ctr_bol_st)++;
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_9), tco);
        if (Get_IP_Byte_2D_Table(CAL_AT(ip_n_max_tol_st)) > n_32)
            return;
        if (Get_IP_Word_2D_Table(CAL_AT(ip_cyc_max_tol_st)) > ZS_U16(ctr_bol_st))
            return;
        start_done();
    }
}

void Calc_t_pu(void)
{
    if (!TST(lv_pl, 1))
        t_pu = 0;
    else if (t_pu < 0xFFFF)
        t_pu++;
}

void Calc_PL_State_FromVS(void)
{
    if (!TST(cdn, 14) || vs != 0) {
        _putbit(0, lv_pl, 10);
    } else if (TST(lv_pl, 10)) {
        if (t_is < 0xFFFF)
            t_is++;
    } else {
        t_is = 0;
        _putbit(1, lv_pl, 10);
    }
}

void Calc_t_min_pu(void)
{
    int at = TST(abs_def, 4);

    if (!TST(lv_ch, 6))
        t_min_pu = at ? c_t_min_pu_at : c_t_min_pu;
    else
        t_min_pu = Get_IP_Word_2D_Table_DWord_YByte(IP2D(at ? 0x521E : 0x5226), n_32);
}
