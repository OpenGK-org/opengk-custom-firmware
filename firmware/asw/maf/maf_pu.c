/*
 * The engine's power-up and part-load states (lv_pl bits 0-6,
 * lv_cdn_diag_maf_dif_ch_int bits 12-15, eng_state and eng_state_marker):
 * trailing throttle, the start (bit 4 until the speed and cycles of the
 * start tolerance are reached), part load (0), power up (1, its timer
 * t_pu against t_min_pu), power-up cut (2) and idle (cdn bit 14), with the
 * minimum speed for leaving idle (n_min_pl_cond), and the idle time t_is
 * at standstill. Replaces maf_pu.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cam/cam.h"
#include "asw/cat/cat.h"
#include "asw/comm/comm.h"
#include "asw/conf/conf.h"
#include "asw/cp/cp.h"
#include "asw/diagcp/diagcp.h"
#include "asw/evap/evap.h"
#include "asw/iga/iga.h"
#include "asw/is/is.h"
#include "asw/ivvt/ivvt.h"
#include "asw/lam/lam.h"
#include "asw/lamb/lamb.h"
#include "asw/lo/lo.h"
#include "asw/maf/maf.h"
#include "asw/plaus/plaus.h"
#include "asw/rbm/rbm.h"
#include "asw/scc/scc.h"
#include "asw/seg/seg.h"
#include "asw/slv/slv.h"
#include "asw/stuck/stuck.h"
#include "asw/sys/sys.h"
#include "asw/teg/teg.h"
#include "asw/th/th.h"
#include "asw/ti/ti.h"
#include "asw/tipr/tipr.h"
#include "asw/toil/toil.h"
#include "asw/tooth/tooth.h"
#include "asw/vls/vls.h"
#include "asw/vs/vs.h"
#include "bits.h"
#include "tables.h"
#include "asw/dtc/dtc.h"
#include "asw/knk/knk.h"
#include "asw/mis/mis.h"
#include "asw/tq/tq.h"
#include "asw/tqi/tqi.h"
#include "asw/work/work.h"

void Calc_t_min_pu(void) __asm__("CALC_T_MIN_PU");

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
    PUTFLAG(1, lv_st);
    state(1, 0x4000);
    Calc_TIA_TCO_Plaus();
    Init_TOil_Model();
    Reset_toil_mes_max_diag();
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
    Diag_DTC_VLS_Up();
    Calc_FSD_Precond();
    Reset_TEG_Mdl();
    Reset_LS_State_Group_2();
    Calc_TQFR_St();
    Reset_TI_CH();
    Set_ti_er_ad();
    Reset_n_max_thd();
    AcComp_StartCond();
    Reset_Nr_IV_SCC();
}

/* below the start speed: back to the start */
static void stalled(unsigned marker)
{
    PUTFLAG(1, lv_st);
    state(1, marker);
    PUTFLAG(0, lv_st_end);
    ti_cast = 0;
    PUTFLAG(0, lv_ti_ast);
    PUTFLAG(0, lv_ast);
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
    PUTFLAG(1, lv_pu);
    eng_state = 4;
    Calc_t_min_pu();
    eng_state_marker = marker;
}

static void mis_reset(void)
{
    PUTFLAG(0, lv_pu_puc_tra_fast);
    PUTFLAG(1, lv_reac);
    if (FLAG(lv_conf_mis))
        ZS_U16(tmr_mis_min_pu) = 0;
}

/* the start finished (the speed and cycles of its tolerance reached) */
static void start_done(void)
{
    if (!FLAG(lv_ct)) {
        PUTFLAG(0, lv_st);
        PUTFLAG(1, lv_pl);
        state(3, 1);
    } else {
        PUTFLAG(0, lv_st);
        _putbit(1, cdn, 14);
        state(2, 4);
    }
    _putbit(1, cdn, 12);
    _putbit(0, lv_pl, 8);
    PUTFLAG(1, lv_st_end);
    if (!TST(lv_n_max_isa_err, 4))
        ZS_U16(tmr_tia_tco_diag) = c_t_tia_tco_diag;
    ZS_U8(tco_eng_start) = tco;
    cycnr_st_ast = 0;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_tal_kf_ti_kns), tia);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_ip_ti_deac_cast), tco);
    if (FLAG(lv_conf_tcu_can))
        ZS_U8(maf_as_base) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cast_at__tia__tco_st));
    else
        ZS_U8(maf_as_base) = Get_IP_Byte_3D_Table(CAL_AT(ip_ti_cast__tia__tco_st));
    PUTFLAG(1, lv_ti_ast);
    PUTFLAG(1, lv_ast);
    _putbit(1, lv_ast, 3);
    _putbit(1, lv_ast, 4);
    PUTFLAG(0, lv_st_es);
    _putbit(0, lv_pl, 7);
    ZS_U16(maf_wf_init) = 0;
    ZS_U16(tmr_max_rest) = c_t_max_rest;
    Init_WF_SegCtr();
    Calc_Fac_WF_VO();
    Reset_ctr_cold_st_3c2();
    Calc_LSH_Up_Init();
    LSH_Down_Heater_Start();
    Reset_LS_Ready();
    Nop_b60cc();
    Lookup_TI_AST_CP();
    Calc_Ctr_Stop_FSD();
    Calc_Thermostat_Diag_State();
    Start_Tmr_Thermostat();
    CatHeat_Coord();
    Calc_ER_Adapt_State();
    Call_Calc_N_SP_Add_Cat();
    Init_IGA_St_Ramp();
    LS_Up_OBD2_Freq_Gated();
    AcComp_AccIn_Alt();
    if (!FLAG(lv_dc)) {
        Set_RBM_Cat_Diag_State();
        Reset_lv_err_maf_tps_ratio_2_24e();
        Set_state_rbm_dtp_noise();
        Set_state_rbm_cps_mecha();
        Set_state_rbm_leak_small();
        Set_state_rbm_leak_large();
        Reset_state_rbm_lsh_up_obd2();
        Reset_state_rbm_lsh_down_obd2();
        Reset_state_rbm_cam_dif_ivvt_in();
        Reset_state_rbm_tco_stuck();
        Reset_state_rbm_tco_stuck_rng();
        Reset_state_rbm_tco_plaus();
        Reset_state_rbm_th_det();
        Reset_state_rbm_vls_up_plaus();
        Reset_state_rbm_vls_up_frq();
        Reset_state_rbm_ls_down_swt();
        Reset_state_rbm_vls_down_plaus();
        Reset_state_rbm_toil_stuck();
        Set_state_rbm_maf_dif_ch();
        Reset_state_rbm_tia_plaus();
        Reset_RBM_Soft();
    }
    OBD_Readiness_Grp3();
    IVVT_CamSp_Group();
    UpdBits_lv_iga_tra_knk();
    Diag_DTC_TCO_Rat();
    Calc_Mis_Ctr_Voltage();
}

void Calc_MAF_Dif_CH_Cond(void)
{
    int err = FLAG(lv_isa_1_err) || FLAG(lv_isa_2_err) || FLAG(lv_tps_plaus_err) ||
              FLAG(lv_tps_err);

    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_6), tco);
    if (FLAG(lv_conf_tcu_can)) {
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_tar_gc_ip_n_min_puc), tar_gc);
        if (err || FLAG(lv_im_rly_accout))
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_accin_min_puc_at));
        else
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_min_puc_at__tco__tar_gc));
    } else {
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_gr_mt_ip_n_min_puc), gr_mt);
        if (err || FLAG(lv_im_rly_accout))
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_accin_min_puc__tco__gr_mt));
        else
            n_min_pl_cond = Get_IP_Byte_3D_Table(CAL_AT(ip_n_min_puc__tco__gr_mt));
    }
    if (err && n_min_pl_cond < c_n_min_puc_diag)
        n_min_pl_cond = c_n_min_puc_diag;

    if (FLAG(lv_pl)) {                                        /* part load */
        if (n_32 < c_n_max_bol_st) {
            PUTFLAG(0, lv_pl);
            stalled(2);
            return;
        }
        if (!FLAG(lv_ct))
            return;
        if (n_eng < n_sp_is_max) {
            PUTFLAG(0, lv_pl);
            _putbit(1, cdn, 14);
            state(2, 0x20);
            return;
        }
        ZS_U16(maf_mmv_dif) = Sat_Sub_U16(maf_mmv, maf_word);
        Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_lm_gmw_s), n_32);
        if (TST(lv_err_tps_det, 7) && tco > c_tco_min_pu && ZS_U8(maf_mmv_dif_byte_1_) > c_maf_mmv_dif_min_pu &&
            Get_IP_Byte_2D_Table(CAL_AT(ip_maf_mmv_min_pu__n)) < ZS_U8(maf_mmv_byte_1_) &&
            (n_32 >= c_n_min_lgrd_pu || n_grd > c_n_grd_min_pu))
            PUTFLAG(1, lv_pu_puc_tra_fast);
        PUTFLAG(0, lv_pl);
        PUTFLAG(1, lv_puc_req);
        power_up(0x400);
        return;
    }
    if (FLAG(lv_pu)) {                                        /* power up */
        if (!FLAG(lv_ct)) {
            PUTFLAG(0, lv_pu);
            PUTFLAG(0, lv_puc_req);
            PUTFLAG(1, lv_pl);
            state(3, 0x800);
            PUTFLAG(0, lv_pu_puc_tra_fast);
            return;
        }
        latch13();
        if (n_eng < n_sp_is_max) {
            PUTFLAG(0, lv_pu);
            PUTFLAG(0, lv_puc_req);
            _putbit(1, cdn, 14);
            state(2, 0x80);
            PUTFLAG(0, lv_pu_puc_tra_fast);
            return;
        }
        if ((lam_bank_1_lam_up_lam_up_carrier & 8) != 0 ||
            (int)n_32 < (int)(ZS_U8(n_hys_pu) + n_min_pl_cond) ||
            (n_32 < c_n_max_inf && c_n_grd_min > n_grd) ||
            (!FLAG(lv_tqi_bol_set) && t_pu <= c_t_max_pu) || t_pu <= t_min_pu) {
            PUTFLAG(0, lv_pu_puc_tra_fast);
            return;
        }
        PUTFLAG(0, lv_pu);
        PUTFLAG(1, lv_puc);
        state(5, 0x100);
        ZS_U8(n_hys_pu) = c_n_hys_max_puc;
        ZS_U16(cycnr_hys_pu) = c_cycnr_hys_puc;
        if (FLAG(lv_conf_mis))
            ZS_U16(tmr_mis_min_pu) = c_t_mis_min_puc;
        return;
    }
    if (FLAG(lv_puc)) {                                        /* power-up cut */
        if (!FLAG(lv_ct)) {
            PUTFLAG(0, lv_puc);
            PUTFLAG(0, lv_puc_req);
            PUTFLAG(1, lv_pl);
            state(3, 0x2000);
            mis_reset();
            return;
        }
        if (!latch13() && n_32 >= n_min_pl_cond)
            return;
        PUTFLAG(0, lv_puc);
        if (n_eng >= n_sp_is_max) {
            power_up(0x200);
        } else {
            PUTFLAG(0, lv_puc_req);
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
        if (!FLAG(lv_ct)) {
            _putbit(0, cdn, 14);
            PUTFLAG(1, lv_pl);
            state(3, 0x10);
            return;
        }
        if (n_eng >= n_sp_is_max) {
            _putbit(0, cdn, 14);
            PUTFLAG(1, lv_puc_req);
            power_up(0x40);
            return;
        }
        if (FLAG(lv_reac))
            latch13();
        return;
    }
    if (FLAG(lv_st)) {                                        /* start */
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
    if (!FLAG(lv_pu))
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
    int at = FLAG(lv_at);

    if (!FLAG(lv_dt))
        t_min_pu = at ? c_t_min_pu_at : c_t_min_pu;
    else
        t_min_pu = Get_IP_Word_2D_Table_DWord_YByte(IP2D(at ? 0x521E : 0x5226), n_32);
}

/* the ignition-off reset of the engine state and the adaptations (moved here
   from maf_dif.c) */
void Reset_Eng_State(void)
{
    if (TST(lv_pl, 7)) {
        _putbit(0, lv_pl, 7);
        PUTFLAG(0, lv_rest);
        tco_rest = 0xFF;
        PUTFLAG(1, lv_st_es);
    }
    PUTFLAG(0, lv_puc_req);
    PUTFLAG(0, lv_puc);
    PUTFLAG(0, lv_pu);
    PUTFLAG(0, lv_pl);
    _putbit(0, cdn, 14);
    PUTFLAG(0, lv_st);
    _putbit(1, cdn, 11);
    ZS_U16(ctr_bol_st) = 0;
    _putbit(1, lv_pl, 8);
    eng_state = 0;
    eng_state_marker = 0x8000;
    PUTFLAG(0, lv_st_end);
    Calc_prs_ex();
    PUTFLAG(0, lv_pu_puc_tra_fast);
    Call_Calc_N_Grd();
    maf_word = 0;
    maf_kgh = 0;
    Set_lv_maf_puls();
    Init_Knock_State();
    Calc_TI_Hom_Base();
    Reset_Cam_Diag();
    if (FLAG(lv_conf_mis))
        ZS_U16(tmr_mis_min_pu) = 0;
    ZS_U8(state_fuel_req) &= 0xFD;
    if (ZS_U8(state_fuel_req) == 0) {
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
            ZS_U16(maf_pwm_cmp) = (unsigned)(((unsigned long)ZS_U16(maf_pwm_base) * 0x20C) >> 16);
        PUTFLAG(0, lv_sov);
        state_diagcp = 0x0D;
        t_diagcp = 0;
        t_pl_diagcp = 0;
        ZS_U16(tmr_step_diagcp) = 0;
        _putbit(0, lv_err_maf_tps_ratio_2, 6);
        _putbit(0, lv_err_maf_tps_ratio_2, 7);
        _putbit(0, lv_err_maf_tps_ratio_2, 8);
        _putbit(0, lv_err_maf_tps_ratio_2, 9);
        PUTFLAG(0, lv_act_diagcps);
        _putbit(0, lv_err_maf_tps_ratio_2, 10);
    }
    AcComp_AccIn_Reset();
    Clr_Out_AJ();
    t_ast = 0;
    if (!FLAG(lv_igk)) {
        Calc_LS_Down_OBD2_PUC();
        Diag_DTC_P0140();
        Calc_Cat_Eff_Ratio();
        if (FLAG(lv_conf_mis)) {
            PUTFLAG(0, lv_er_carb_b4);
            ZS_U8(mis_b4_obd_ctr_save) = mis_b4_obd_ctr;
            Init_Misfire_Counters();
        }
        Init_Fault_Table_1();
        OBD_Readiness_DTC();
        Calc_Fmy_Count();
        PUTFLAG(0, lv_cyc_wup);
        DTC_Update_Immediate(dtc_rec_tco_lam__addr, DTC_DESC(DTC_ID_0x11_P0125_TCO_LAM));
        PUTFLAG(TST(dtc_status_work, 6), lv_tco_plaus_err);
        if (ZS_U8(dtc_done_tco_lam) & 0x20)
            ZS_U16(dtc_ncpl_1_) &= 0xFFFD;
    }
    ZS_U16(tmr_tia_tco_diag) = 0;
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
