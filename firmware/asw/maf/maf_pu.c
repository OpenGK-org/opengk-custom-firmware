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

void Calc_t_min_pu(void) __asm__("CALC_T_MIN_PU");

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
