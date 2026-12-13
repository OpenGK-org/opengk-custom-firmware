/*
 * EVAP leak diagnosis (DiagCP): the state machine, the interruption state
 * and condition check that start and hold it, and the end of a diagnosis.
 *
 * DiagCP_State_Dispatch: each call counts t_diagcp, ends a finished
 * diagnosis (state 11, after the delay) or closes the purge after it (12),
 * stops or holds on the interruption state and otherwise runs the state's
 * step:
 *
 *   1  the pressure's noise over c_t_1_dif_diagcp (its spread and slope)
 *   2  the purge valve closing, 3 the shut-off valve's delay,
 *   4  the pressure settling (dynamics), 5 the pressure's offset,
 *   6  the base model (integrating the pressure; the mechanics check),
 *   7  the evacuation's start, 8 the evacuation (its gradient, the volume,
 *      the leak DTCs when the time runs out or the lambda shifts),
 *   9  the pressure's slope after it, 10 the model's evaluation (the leak
 *      diameter and its DTCs, or the vapour check),
 *   14 the vapour check (the purge's flow against the lambda shift),
 *   15 its start.
 *
 * The four leak DTCs (records 0D31CH + 14k, k 0-3: lv_cps_err bit 10+k,
 * group bit 400H << k) are reported in a different order on each path, and
 * which of the others are cleared differs between them; the code keeps
 * each path's order.
 *
 * DiagCP_IntrState (whether a fault, the driving state or the tank's
 * conditions stop or hold the diagnosis; its result read in RL4) and
 * DiagCP_CDN_Check (the conditions that start it), both near (the
 * dispatcher calls them with CALLA, plaus_tps.c DiagCP_CDN_Check), and
 * the event log entry.
 *
 * The end of a diagnosis (its result in R12L: 0/1 the fault path, 2 the
 * component check, which with conf_diagcp 2 counts as the fault path),
 * with the purge's part-load time, the state, the interruption bits and
 * the end-of-line sequence. And the tank pressure's dynamic watch
 * (DiagCP_Calc_DtpDyw: the mean of the pressure and its last value, the
 * step to it, and whether that is below the limit in R12, the result in
 * RL4). It leaves the limit in R5, which diagcp_st7.a66 read (RH5) much
 * later on a path the caller check couldn't rule out, so the C returns a
 * long: the limit in R5, the result in R4; its callers are all C now and
 * read the result alone.
 *
 * The assembly was diagcp_intr.a66's dispatcher, jumping through the
 * table at 505EH (data_0xa0500.a66) into arms in diagcp_cp.a66,
 * dtp_st6.a66, diagcp_st7.a66 and vap.a66 that all ended in vap.a66's
 * DiagCP_State_Nop popping the R8/R9 the dispatcher pushed. Here the dispatcher is
 * a switch over near arms; the table still holds their offsets (and
 * DiagCP_State_Nop's, an empty near function now), so they stay at
 * diagcp_intr.a66's place in the layout. plaus_tps.c calls the dispatcher
 * (far). Callers read nothing afterwards (tools/callers.py). Replaces
 * diagcp_intr.a66, diagcp_cp.a66, dtp_st6.a66, diagcp_st7.a66 and
 * vap.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/diagcp/diagcp.h"
#include "asw/dtc/dtc.h"
#include "asw/dtp/dtp.h"
#include "bits.h"
#include "evlog.h"

void _near DiagCP_St0_Precond(void) __asm__("DIAGCP_ST0_PRECOND");
void _near DiagCP_St1(void) __asm__("DIAGCP_ST1");
void _near DiagCP_St2(void) __asm__("DIAGCP_ST2");
void _near DiagCP_St3(void) __asm__("DIAGCP_ST3");
void _near DiagCP_St4(void) __asm__("DIAGCP_ST4");
void _near DiagCP_St5(void) __asm__("DIAGCP_ST5");
void _near DiagCP_St6(void) __asm__("DIAGCP_ST6");
void _near DiagCP_St7_EvacLeakMeas(void) __asm__("DIAGCP_ST7_EVACLEAKMEAS");
void _near DiagCP_St8(void) __asm__("DIAGCP_ST8");
void _near DiagCP_St9_ModelEval(void) __asm__("DIAGCP_ST9_MODELEVAL");
void _near DiagCP_VapCheck_Fault(void) __asm__("DIAGCP_VAPCHECK_FAULT");
void _near DiagCP_VapCheck(void) __asm__("DIAGCP_VAPCHECK");
void _near DiagCP_Noise_Abort(void) __asm__("DIAGCP_NOISE_ABORT");
void _near DiagCP_State_Nop(void) __asm__("DIAGCP_STATE_NOP");
unsigned long _near DiagCP_Calc_DtpDyw(unsigned lim) __asm__("DIAGCP_CALC_DTPDYW");
unsigned char _near DiagCP_IntrState(void) __asm__("DIAGCP_INTRSTATE");
void _near DiagCP_SetFaultState(unsigned char r) __asm__("DIAGCP_SETFAULTSTATE");

#define RATIO2 lv_err_maf_tps_ratio_2
#define NOK    lv_diagcp_cdn_nok
#define ACT    lv_act_diagcps
#define NCPL    ZS_U16(dtc_ncpl_2_)
#define M06    ZS_U16(dtc_nrdy_2_)
#define NENA    ZS_U16(dtc_nena_2_)
#define STEP_TMR   ZS_U16(tmr_step_diagcp)
#define SUMDIA sum_obd_diag_ram_sum_diagcp
/* the leak DTCs: record, DTC table entry, the bit for lv_cps_err and the group;
   TRIP the record's trip counter (+0CH, dtc_debounced.c) */
#define REC(k)  (dtc_rec_cp_0__addr + 14U * (k))
#define DTC(k)  (DTC_DESC(DTC_ID_CP_0) + 0x16U * (k))
#define LEAK_BIT(k) (0x400U << (k))
#define TRIP(k) (*(volatile unsigned char *)(REC(k) + 12U))     /* dtc_trip_cp_0 ... _3 */
#define OTHERS(k) (0x3C00U & ~LEAK_BIT(k))

/* event 33h into the ring at 0F64EH (32 entries; full drops the oldest) */
void Queue_DiagCP_Evap_Counters(void)
{
    ZS_U16(tmr_evap_ctr_diagcp) = 5;
    evlog_mid(0x33);
}

/* a fault that stops the diagnosis */
static _Bool any_fault(void)
{
    return TST(lv_cam_err, 7) || TST(lv_cam_err, 8) || TST(lv_cam_err, 12) || TST(lv_cam_err, 13) ||
           TST(lv_cam_err, 14) || TST(lv_lam_lim_1_err, 0) || TST(lv_lam_lim_1_err, 1) ||
           TST(lv_dur_igc_0_err, 13) || TST(lv_dur_igc_0_err, 14) || TST(lv_ecu_err, 0) ||
           TST(lv_dur_igc_0_err, 15) || TST(lv_cam_err, 10) || TST(lv_cam_err, 11) ||
           TST(lv_cam_err, 0) || TST(lv_cam_err, 1) || TST(lv_lam_lim_1_err, 3) ||
           TST(lv_lam_lim_1_err, 5) || TST(lv_lam_lim_1_err, 6) || TST(lv_lam_lim_1_err, 13) ||
           TST(lv_lam_lim_1_err, 7) || TST(lv_lam_lim_1_err, 11) || TST(lv_cps_err, 4) ||
           TST(lv_cps_err, 7) || ZS_U8(dtc_abc_dtp_con) != 0 || TST(lv_cps_err, 5) || TST(lv_cps_err, 15) ||
           TST(lv_cps_err, 14) || TST(lv_cam_err, 2) || TST(lv_cam_err, 3) ||
           (lv_dur_igc_0_err & 0xFF) != 0 || TST(lv_er_carb_b4, 4);
}

/* 0 run, 1 hold, 2 stopped by a fault */
unsigned char _near DiagCP_IntrState(void)
{
    if (any_fault()) {
        _putbit(1, RATIO2, 13);
        ZS_U16(dtc_nena_2_) &= 0xC1BF;
        return 2;
    }
    _putbit(0, RATIO2, 13);
    if (!TST(lv_ecu_stat, 12) || TST(lv_cp_set_close, 6) || !(lam_bank_1_lam_up_lam_up_carrier & 1))
        return 1;
    if (eol_state_diagcp != 1 && tam_min_diagcp < c_tam_min_diagcp)
        return 1;
    if (eol_state_diagcp == 1 && cl_mmv_diagcp > c_cl_mmv_max_eol)
        return 1;
    if (vs_rr > 0 && (state_diagcp == 8 || state_diagcp == 9 || state_diagcp == 10)) {
        intr_state_diagcp |= 0x200;
        if (state_diagcp != 8)
            return 1;
        _putbit(0, RATIO2, 8);
        _putbit(0, RATIO2, 9);
        _putbit(0, NOK, 9);
        _putbit(0, NOK, 10);
        ZS_U16(tmr_step_diagcp) = 0;
        state_diagcp = 12;
        return 0;
    }
    if (vs_rr < c_vs_max_diagcp)
        return 0;
    return state_diagcp <= 7;
}

void _near DiagCP_CDN_Check(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4))
        return;
    if (cp_state == 3) {
        _putbit(1, NOK, 0);
    } else if (TST(NOK, 0) && cp_state == 4) {
        _putbit(0, NOK, 0);
        if (cl_mmv < c_cl_mmv_pl_diagcp && rel_flow_cps > c_rel_flow_min_cp_diagcp)
            t_pl_diagcp = c_t_1_pl_diagcp;
        else
            t_pl_diagcp = c_t_2_pl_diagcp;
    }
    if (TST(RATIO2, 10))
        return;
    if (!TST(lv_err_pres_mwss, 10) && TST(lv_err_pres_mwss, 11) && t_ast >= c_t_min_diagcp) {
        tam_min_diagcp = tam;
        _putbit(1, lv_err_pres_mwss, 10);
    }
    cdn_state_diagcp = DiagCP_IntrState();
    /* the end-of-line test starts at once */
    if (!(eol_state_diagcp == 1 && cdn_state_diagcp == 0 && cp_state != 0 && t_ast > ZS_U16(t_ast_min_cp) &&
          dtp_sword < c_dtp_max_diagcp && dtp_sword > c_dtp_min_diagcp)) {
        if (state_diagcp != 0 || cdn_state_diagcp != 0 || maf_fac_alti_mmv < c_maf_fac_alti_max_diagcp ||
            tco <= c_ti_tco_ad_min || t_ast < c_t_min_diagcp || t_pl_diagcp != 0 ||
            dtp_sword >= c_dtp_max_diagcp || dtp_sword <= c_dtp_min_diagcp ||
            !((cp_state == 4 && cl_mmv <= c_cl_mmv_norm_diagcp_max) ||
              (TST(lv_fcut_fast, 9) && cl_mmv_norm_purge_end <= c_cl_mmv_norm_diagcp_max)) ||
            TST(NOK, 1)) {
            if (cdn_state_diagcp == 2)
                intr_state_diagcp |= 1;
            return;
        }
    }
    if (cl_mmv > c_cl_mmv_norm_diagcp || cl_mmv_norm_purge_end > c_cl_mmv_norm_diagcp)
        _putbit(1, NOK, 2);
    t_diagcp = 0;
    intr_state_diagcp = 0;
    ZS_U8(ctr_dtp_rec_diagcp) = 0;
    ZS_U8(ctr_prs_dyn_ok_diagcp) = 0;
    dtp_mv_per_sword = 0;
    t_dtp_grd_diagcp = 0;
    _putbit(0, NOK, 1);
    ZS_U16(tmr_dly_eol_diagcp) = 0;
    ZS_U8(abc_cps_mecha) = 0;
    _putbit(1, RATIO2, 10);
    state_diagcp = 1;
}

/* a DTC record updated: its error bit from the work status, its group bit
   cleared when the record is done */
static void upd(unsigned rec, unsigned dtc, unsigned m)
{
    DTC_Update_Immediate(rec, dtc);
    if (TST(dtc_status_work, 6))
        lv_cps_err |= m;
    else
        lv_cps_err &= ~m;
    if (*(volatile unsigned char *)(rec + 10U) & 0x20)
        NCPL &= ~m;
}

static void leak(unsigned k)
{
    upd(REC(k), DTC(k), LEAK_BIT(k));
}

/* the same with the test result set to 8 first */
static void leak8(unsigned k)
{
    ZS_U8(dtc_test_result) = 8;
    leak(k);
}

/* group and mode-06 availability bits cleared */
static void both(unsigned m)
{
    NCPL &= ~m;
    M06 &= ~m;
}

static void sum_inc(void)
{
    if (SUMDIA != 0xFFFF)
        SUMDIA++;
}

/* a step's timer started (ratio-2 bit 8, nok bit 9) and its end (both off) */
static void start(unsigned t)
{
    _putbit(1, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(1, NOK, 9);
    _putbit(0, NOK, 10);
    STEP_TMR = t;
}

static void stop(void)
{
    _putbit(0, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(0, NOK, 9);
    _putbit(0, NOK, 10);
    STEP_TMR = 0;
}

static _Bool idle(void)
{
    return !TST(RATIO2, 8) && !TST(RATIO2, 9);
}

static void to12(void)
{
    stop();
    state_diagcp = 12;
}

static void fault(unsigned bits, unsigned char r)
{
    intr_state_diagcp |= bits;
    DiagCP_SetFaultState(r);
}

static _Bool dyw(unsigned lim)
{
    return (unsigned char)DiagCP_Calc_DtpDyw(lim) == 1;
}

/* the air mass PWM's base scaled, unless the output is requested */
static void maf_base(unsigned k)
{
    if (!TST(state_out_req, 9))
        ZS_U16(maf_pwm_cmp) = (unsigned)(((unsigned long)ZS_U16(maf_pwm_base) * k) >> 16);
}

/* the pressure summed for its mean over a step (until the timer ends) */
static void sum_dtp(void)
{
    ZS_S32(dtp_sum_diagcp) += dtp_sword;
    ctr_sum_dtp++;
}

/* the step's mean (dtp_mv_per_sword) and, from the second step, its slope */
static _Bool slope(unsigned char t)
{
    ZS_S16(dtp_mv_per_sword_old) = dtp_mv_per_sword;
    dtp_mv_per_sword = Div_S32_S16_Round(ZS_S32(dtp_sum_diagcp), (int)ctr_sum_dtp);
    if (ZS_U8(ctr_dtp_rec_diagcp) < 2)
        return 0;
    dtp_slop = Div_S16_Round_Sat(Sat_Sub_S16(dtp_mv_per_sword, ZS_S16(dtp_mv_per_sword_old)), (unsigned)t - 1);
    return 1;
}

/* state 1: the pressure's noise */
void _near DiagCP_St0_Precond(void)
{
    if (idle()) {
        ZS_S16(dtp_max_prs_dyn) = dtp_sword;
        ZS_S16(dtp_min_prs_dyn) = dtp_sword;
        ZS_U8(ctr_prs_dyn_ok_diagcp)++;
        ZS_U8(ctr_dtp_rec_diagcp)++;
        _putbit(1, ACT, 7);
        _putbit(1, ACT, 6);
        ctr_sum_dtp = 0;
        ZS_S32(dtp_sum_diagcp) = 0;
        start(c_t_1_dif_diagcp);
        return;
    }
    if (!TST(RATIO2, 9)) {
        if (dtp_sword > ZS_S16(dtp_max_prs_dyn))
            ZS_S16(dtp_max_prs_dyn) = dtp_sword;
        else if (dtp_sword < ZS_S16(dtp_min_prs_dyn))
            ZS_S16(dtp_min_prs_dyn) = dtp_sword;
        dtp_dif_prs_dyn_sword = Sat_Sub_S16(ZS_S16(dtp_max_prs_dyn), ZS_S16(dtp_min_prs_dyn));
        if (dtp_dif_prs_dyn_sword > c_dtp_dif_max_diagcp) {
            _putbit(0, ACT, 7);
            intr_state_diagcp |= 0x20;
        }
        sum_dtp();
        return;
    }
    stop();
    if (!slope(c_t_1_dif_diagcp))
        return;
    if ((int)Abs_S16_Simple(dtp_slop) >= c_dtp_slop_max)
        _putbit(0, ACT, 6);
    if (TST(ACT, 7) && TST(ACT, 6)) {
        if (ZS_U8(ctr_dtp_rec_diagcp) < c_max_prs_dyn_diagcp || ZS_U8(ctr_prs_dyn_ok_diagcp) == c_min_prs_dyn_diagcp) {
            if (ZS_U8(ctr_prs_dyn_ok_diagcp) < c_min_prs_dyn_diagcp)
                return;
            intr_state_diagcp &= 0xFFDF;
            state_diagcp = 2;
            cdn_dtp_noise_state_diag = 1;
        } else {
            fault(0x20, 0);
        }
        return;
    }
    ZS_U8(ctr_prs_dyn_ok_diagcp) = 0;
    if (ZS_U8(ctr_dtp_rec_diagcp) >= c_max_prs_dyn_diagcp)
        DiagCP_Noise_Abort();
}

/* state 2: the purge valve closing */
void _near DiagCP_St1(void)
{
    if (idle()) {
        flow_sp_cps_ext = flow_sp_cps;
        _putbit(1, ACT, 3);
        _putbit(0, ACT, 5);
        start(c_t_close_cps_diagcp);
        return;
    }
    if (TST(RATIO2, 9)) {
        stop();
        flow_sp_cps_ext = 0;
        state_diagcp = 3;
        return;
    }
    if (flow_sp_cps_ext > 0) {
        flow_sp_cps_ext = Sat_Sub_U16(flow_sp_cps_ext, c_maf_cps_sp_close_diagcp);
        return;
    }
    stop();
    state_diagcp = 3;
}

/* state 3: the shut-off valve's delay */
void _near DiagCP_St2(void)
{
    if (idle()) {
        start(c_t_dly_close_sov_diagcp);
        return;
    }
    if (!TST(RATIO2, 9))
        return;
    maf_base(0xFDF3);
    _putbit(1, RATIO2, 5);
    stop();
    state_diagcp = 4;
}

/* state 4: the pressure settling */
void _near DiagCP_St3(void)
{
    if (!dyw(c_dtp_dyw_1)) {
        fault(4, 0);
        return;
    }
    if (idle()) {
        start(c_t_dly_cor_beg_diagcp);
        return;
    }
    if (!TST(RATIO2, 9))
        return;
    stop();
    state_diagcp = 5;
}

/* state 5: the pressure's offset after four calls */
void _near DiagCP_St4(void)
{
    int mv;

    if (!TST(RATIO2, 6)) {
        _putbit(1, RATIO2, 6);
        _putbit(0, RATIO2, 7);
        ctr_sum_dtp = 0;
        return;
    }
    if (ctr_sum_dtp < 4) {
        ctr_sum_dtp++;
        return;
    }
    _putbit(0, RATIO2, 6);
    _putbit(1, RATIO2, 7);
    mv = dtp_mv;
    dtp_ofs += mv;
    dtp_sword = Sat_Sub_S16(dtp_sword, mv);
    Fill_DTP_Ring(dtp_sword);
    state_diagcp = 6;
    ctr_sum_dtp = 0;
    tot_dif_sig_bas = 0;
    tot_sum_dtp = (unsigned)c_t_1_diagcp << 1;
}

/* state 6: the base model, and the mechanics check while integrating */
void _near DiagCP_St5(void)
{
    if ((unsigned char)DiagCP_Calc_DtpDyw(c_dtp_dyw_1) == 0)
        intr_state_diagcp |= 4;
    dtp_dif_cor_sword = dtp_mv;
    if (dtp_sword >= c_hys_neg_dtp_diagcp && dtp_sword <= c_hys_pos_dtp_diagcp)
        dtp_sword = 0;
    dtp_cor = Sat_Sub_S16(dtp_sword, c_dtp_bas_cor);
    if (ctr_sum_dtp < tot_sum_dtp) {
        unsigned char n;

        tot_dif_sig_bas = Calc_DiagCP_Dtp(dtp_cor, ctr_sum_dtp, tot_dif_sig_bas);
        ctr_sum_dtp++;
        if (dtp_dif_cor_sword >= c_dtp_dif_cps_diagcp) {
            if (ZS_U8(abc_cps_mecha) != 0)
                ZS_U8(abc_cps_mecha)--;
            return;
        }
        n = (unsigned char)Sat_Add_U8(ZS_U8(abc_cps_mecha), c_abc_inc_cps_mecha);
        ZS_U8(abc_cps_mecha) = n;
        if (n < c_abc_max_cps_mecha)
            return;
        ZS_U8(abc_cps_mecha) = c_abc_max_cps_mecha;
        dtp_dif_cor_mod_6_sword = dtp_mv;
        ZS_U8(dtc_test_result) = 8;
        upd(dtc_rec_cp_4__addr, DTC_DESC(DTC_ID_CP_4), 0x40);
        NENA &= 0xC3FF;
        intr_state_diagcp |= 0x4000;
        _putbit(1, NOK, 13);
        DiagCP_SetFaultState(2);
        return;
    }
    diagcp_mdl_bas = Calc_DiagCP_Scale(tot_dif_sig_bas);
    diagcp_mdl_estim = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(ip3d_diagcp_mdl_estim__near), diagcp_mdl_bas, tam);
    if (intr_state_diagcp & 4) {
        DiagCP_SetFaultState(0);
        return;
    }
    if (diagcp_mdl_bas > c_diagcp_mdl_bas_max) {
        fault(0x40, 1);
        return;
    }
    if (diagcp_mdl_bas > c_diagcp_mdl_bas_min)
        _putbit(1, NOK, 2);
    dtp_dif_cor_mod_6_sword = dtp_mv;
    upd(dtc_rec_cp_4__addr, DTC_DESC(DTC_ID_CP_4), 0x40);
    M06 &= 0xFFBF;
    stop();
    _putbit(1, NOK, 14);
    state_diagcp = 7;
    flow_sp_cps_ext = c_maf_cps_sp_inc_diagcp;
}

/* state 7: the evacuation's start */
void _near DiagCP_St6(void)
{
    dtp_evac_beg_diagcp = dtp_mv;
    if (dtp_mv <= c_hys_neg_dtp_diagcp) {
        fault(0x4000, 0);
        return;
    }
    maf_mmv_diagcp = maf_word;
    state_diagcp = 8;
}

/* the evacuation's time out with the pressure below its minimum: the leak
   DTCs from k 2, then 3, 1, 0 */
static void evac_leak(void)
{
    leak8(2);
    intr_state_diagcp |= 0x2000;
    if (TRIP(2) == 3) {
        both(LEAK_BIT(1));
        both(LEAK_BIT(0));
    }
    if (TRIP(3) != 0) {
        leak8(3);
        both(OTHERS(3));
    } else {
        both(LEAK_BIT(3));
    }
    if (TRIP(1) != 0) {
        leak8(1);
        both(OTHERS(1));
    } else {
        NENA &= ~LEAK_BIT(1);
    }
}

/* the evacuation's end with a leak: the counter, the state 12 */
static void evac_end(void)
{
    if (TRIP(0) != 0) {
        leak8(0);
        both(OTHERS(0));
    } else {
        NENA &= ~LEAK_BIT(0);
    }
    sum_inc();
    stop();
    _putbit(0, NOK, 2);
    _putbit(1, NOK, 15);
    state_diagcp = 12;
}

/* the evacuation's gradient against the base's, the volume from both and
   the air mass's filter (a jump in the air mass ends the diagnosis) */
static void evac_grd(void)
{
    int a, b;
    unsigned char f, g;

    t_dtp_grd_diagcp++;
    dtp_dif_act_grd_diagcp = dtp_dif_act_sword;
    a = Div_S32_S16_Round((long)dtp_dif_cor_sword * 8, c_t_1_diagcp);
    b = Div_S32_S16_Round((long)dtp_dif_act_grd_diagcp * 16, (int)t_dtp_grd_diagcp);
    dtp_grd = Sat_Sub_S16(b, a);
    f = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(ip2d_fac_diagcp_vol__near), diagcp_mdl_bas);
    g = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(ip2d_diagcp_vol__near), (unsigned)dtp_grd + 0x8000U);
    diagcp_vol = (unsigned char)Mul_S16_Q7_Sat(g, f);
    maf_mmv_diagcp = Interp_U16(maf_mmv_diagcp, maf_word, (unsigned)c_maf_mmv_crlc_diagcp << 8);
    if (Abs_Diff_U16(maf_mmv_diagcp, maf_word) >= c_maf_mmv_diagcp) {
        intr_state_diagcp |= 0x100;
        to12();
    }
}

/* the pressure's rise while the flow is at its set point: held for
   c_t_dtp_mv_evac_inc (every other call), then whether it stayed */
static void evac_inc(void)
{
    unsigned char t;

    if (flow_sp_cps_ext != c_maf_cps_sp_diagcp || TST(RATIO2, 11)) {
        _putbit(0, RATIO2, 12);
        t_dly_dtp_evac_inc = 0;
        dtp_mv_ref = 0;
        return;
    }
    if (!TST(RATIO2, 12) && Sat_Sub_S16(dtp_mv, ZS_S16(dtp_mv_old_evac)) >= c_dtp_mv_evac_dif &&
        dtp_mv >= c_dtp_mv_evac_thd) {
        if (t_dly_dtp_evac_inc == 0) {
            t_dly_dtp_evac_inc = c_t_dtp_mv_evac_inc;
            dtp_mv_ref = ZS_S16(dtp_mv_old_evac);
            _putbit(1, RATIO2, 12);
            _putbit(0, NOK, 3);
        }
        return;
    }
    t = t_dly_dtp_evac_inc;
    if (t == 0)
        return;
    if (TST(NOK, 3)) {
        t_dly_dtp_evac_inc = --t;
        if (t == 0) {
            _putbit(0, RATIO2, 12);
            if (Abs_S16_Safe(Sat_Sub_S16(dtp_mv, dtp_mv_ref)) <= c_dtp_mv_evac_inc)
                _putbit(1, RATIO2, 11);
        }
    }
    _putbit(!TST(NOK, 3), NOK, 3);
}

/* state 8: the evacuation */
void _near DiagCP_St7_EvacLeakMeas(void)
{
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 14)) {
        intr_state_diagcp |= 0x4000;
        to12();
        return;
    }
    if (!dyw(c_dtp_dyw_2)) {
        intr_state_diagcp |= 8;
        to12();
        return;
    }
    if (idle()) {
        start(c_t_max_cps);
        lam_mv_1_diagcp = lam_bank_1_lam_up_lam_mv;
        _putbit(0, RATIO2, 11);
        _putbit(0, RATIO2, 12);
        dtp_mv_ref = 0;
        t_dly_dtp_evac_inc = 0;
        ZS_S16(dtp_mv_old_evac) = dtp_mv;
        dtp_evac_mmv = dtp_sword;
        dtp_evac_slop = 0;
        dtp_evac_slop_mmv = 0;
        _putbit(0, NOK, 6);
        _putbit(0, NOK, 5);
        _putbit(0, NOK, 4);
        ZS_U16(tmr_fac_slop_mmv_diagcp) = c_t_max_fac_slop_mmv;
        return;
    }
    dtp_dif_act_sword = Sat_Sub_S16(dtp_mv, dtp_evac_beg_diagcp);
    if (t_dtp_grd_diagcp < c_t_dtp_grd_diagcp)
        evac_grd();
    evac_inc();
    ZS_S16(dtp_mv_old_evac) = dtp_mv;
    if (TST(NOK, 6)) {
        Calc_DiagCP_Evac_Slop();
    } else {
        Calc_Slop_MMV();
        _putbit(1, NOK, 6);
    }
    if (TST(RATIO2, 9)) {
        dtp_mv_mod_6_sword = dtp_mv;
        if (dtp_mv < c_dtp_dif_min_diagcp) {
            evac_leak();
        } else {
            leak8(3);
            intr_state_diagcp |= 0x2000;
            if (TRIP(3) == 3) {
                both(LEAK_BIT(1));
                both(LEAK_BIT(0));
            }
            if (TRIP(2) != 0) {
                leak8(2);
                both(OTHERS(2));
            } else {
                both(LEAK_BIT(2));
            }
            if (TRIP(1) != 0) {
                leak8(1);
                both(OTHERS(1));
            } else {
                NENA &= ~LEAK_BIT(1);
            }
        }
        evac_end();
        return;
    }
    if (Sat_Sub_S16(lam_bank_1_lam_up_ti_lam, lam_mv_1_diagcp) < c_lam_min_diagcp) {
        intr_state_diagcp |= 0x80;
        to12();
        return;
    }
    if (dtp_mv > c_dtp_dif_diagcp) {
        if (!TST(RATIO2, 11)) {
            unsigned f = Sat_Add_U16_FFFF(flow_sp_cps_ext, c_maf_cps_sp_inc_diagcp);

            flow_sp_cps_ext = f < c_maf_cps_sp_diagcp ? f : c_maf_cps_sp_diagcp;
            return;
        }
        dtp_mv_mod_6_sword = dtp_mv;
        evac_leak();
        evac_end();
        return;
    }
    ZS_S16(dtp_mv_evac_end) = dtp_mv;
    leak(3);
    M06 &= ~LEAK_BIT(3);
    flow_sp_cps_ext = 0;
    _putbit(1, ACT, 4);
    stop();
    _putbit(1, ACT, 0);
    state_diagcp = 9;
    ZS_U8(ctr_dtp_rec_diagcp) = 0;
    dtp_mv_per_sword = dtp_mv;
}

/* state 9: the pressure's slope after the evacuation (or, the pressure
   high, the model's integration; enough records, no leak) */
void _near DiagCP_St8(void)
{
    if (dtp_mv < c_dtp_mv_min_diagcp) {
        fault(0x1000, 0);
        return;
    }
    if (!dyw(c_dtp_dyw_2)) {
        fault(8, 0);
        return;
    }
    if (eol_state_diagcp != 1 && (diagcp_vol < c_diagcp_vol_min || diagcp_vol > c_diagcp_vol_max)) {
        fault(0x800, 0);
        return;
    }
    if (dtp_mv > c_dtp_diagcp) {
        _putbit(1, ACT, 8);
        state_diagcp = 10;
        ctr_sum_dtp = 0;
        tot_dif_sig_diag = 0;
        tot_sum_dtp = (unsigned)c_t_2_diagcp << 1;
        return;
    }
    if (ZS_U8(ctr_dtp_rec_diagcp) >= c_max_dtp_rec_diagcp) {
        diagcp_ar = 0;
        diagcp_dia = 0;
        diagcp_dia_mod_6 = 0;
        dtp_mv_mod_6_sword = ZS_S16(dtp_mv_evac_end);
        leak(1);
        leak(0);
        leak(2);
        M06 &= 0xE3FF;
        sum_inc();
        _putbit(1, ACT, 1);
        DiagCP_SetFaultState(2);
        return;
    }
    if (idle()) {
        _putbit(1, ACT, 6);
        ctr_sum_dtp = 0;
        ZS_S32(dtp_sum_diagcp) = 0;
        start(c_t_2_dif_diagcp);
        return;
    }
    if (!TST(RATIO2, 9)) {
        sum_dtp();
        return;
    }
    stop();
    ZS_U8(ctr_dtp_rec_diagcp)++;
    if (!slope(c_t_2_dif_diagcp))
        return;
    if (dtp_slop >= c_dtp_slop_min)
        return;
    fault(0x1000, 0);
}

/* state 10: the model's evaluation, the leak's diameter */
void _near DiagCP_St9_ModelEval(void)
{
    unsigned char d;

    if (!dyw(c_dtp_dyw_3)) {
        fault(0x10, 0);
        return;
    }
    if (ctr_sum_dtp < tot_sum_dtp) {
        tot_dif_sig_diag = Calc_DiagCP_Dtp(dtp_sword, ctr_sum_dtp, tot_dif_sig_diag);
        ctr_sum_dtp++;
        return;
    }
    diagcp_mdl_diag = Calc_DiagCP_Scale(tot_dif_sig_diag);
    diagcp_mdl_end = Sat_Sub_U16(diagcp_mdl_diag, diagcp_mdl_estim);
    diagcp_ar = DiagCP_Calc_Vol(diagcp_mdl_end);
    d = Lookup_DiagCP_Vol(diagcp_ar);
    diagcp_dia = d;
    if (d > c_diagcp_dia_min_vap_chk && d < c_diagcp_dia_max_vap_chk &&
        diagcp_mdl_bas < c_diagcp_mdl_bas_max_vap_chk) {
        stop();
        state_diagcp = 15;
        return;
    }
    dtp_mv_mod_6_sword = ZS_S16(dtp_mv_evac_end);
    _putbit(0, NOK, 7);
    if (diagcp_dia <= c_diagcp_dia_min) {
        diagcp_dia_mod_6 = diagcp_dia;
        leak(2);
        M06 &= ~LEAK_BIT(2);
        leak(1);
        M06 &= ~LEAK_BIT(1);
        leak(0);
        M06 &= ~LEAK_BIT(0);
    } else {
        both(LEAK_BIT(2));
        if (TST(NOK, 2)) {
            _putbit(1, NOK, 7);
            intr_state_diagcp |= 0x4000;
        } else if (diagcp_dia > c_diagcp_dia_max) {
            diagcp_dia_mod_6 = diagcp_dia;
            leak8(1);
            intr_state_diagcp |= 0x2000;
            if (TRIP(1) == 3)
                both(OTHERS(1));
            if (TRIP(2) != 0) {
                leak8(2);
                both(LEAK_BIT(1));
                both(LEAK_BIT(0));
            }
            if (TRIP(0) != 0)
                leak8(0);
            else
                both(LEAK_BIT(0));
        } else if (TST(ACT, 5)) {
            _putbit(1, NOK, 7);
            intr_state_diagcp |= 0x400;
        } else {
            diagcp_dia_mod_6 = diagcp_dia;
            leak8(0);
            intr_state_diagcp |= 0x2000;
            if (TRIP(0) == 3)
                both(OTHERS(0));
            if (TRIP(2) != 0) {
                leak8(2);
                both(LEAK_BIT(1));
                both(LEAK_BIT(0));
            }
            if (TRIP(1) != 0)
                leak8(1);
            else
                both(LEAK_BIT(1));
        }
    }
    if (TST(NOK, 7)) {
        DiagCP_SetFaultState(0);
    } else {
        sum_inc();
        _putbit(1, ACT, 2);
        DiagCP_SetFaultState(2);
    }
}

/* state 14: the vapour check, the purge's flow against the lambda shift */
void _near DiagCP_VapCheck_Fault(void)
{
    int d;

    if (!dyw(c_dtp_dyw_4)) {
        flow_sp_cps_vap_chk = 0;
        flow_sp_cps_ext = 0;
        fault(8, 0);
        return;
    }
    maf_base(0x20C);
    _putbit(0, RATIO2, 5);
    d = Sat_Sub_S16(lam_bank_1_lam_up_ti_lam, lam_0_cp_vap_chk);
    if (d <= c_lam_min_vap_chk || d >= c_lam_max_vap_chk || (lam_bank_1_lam_up_lam_up_carrier & 4)) {
        if (flow_sp_cps_vap_chk == 0) {
            intr_state_diagcp |= 2;
            fault(8, 0);
        } else {
            flow_sp_cps_vap_chk = Sat_Sub_U16(flow_sp_cps_vap_chk, c_maf_cps_sp_dec_vap_chk);
        }
    } else if ((cl_mmv_vap_chk_grd_sum > c_cl_mmv_grd_max_vap_chk || cl_mmv_vap_chk > c_cl_vap_chk_max) &&
               diagcp_mdl_bas < c_diagcp_mdl_bas_max_vap_chk) {
        if (flow_sp_cps_vap_chk == 0) {
            flow_sp_cps_vap_chk = 0;
            fault(0x8000, 0);
        } else {
            flow_sp_cps_vap_chk = Sat_Sub_U16(flow_sp_cps_vap_chk, c_maf_cps_sp_dec_vap_chk);
        }
    } else {
        int c, q;
        unsigned k;

        if (t_vap_chk >= c_t_max_cps_vap_chk) {
            if (flow_sp_cps_vap_chk == 0)
                _putbit(1, NOK, 8);
            else
                flow_sp_cps_vap_chk = Sat_Sub_U16(flow_sp_cps_vap_chk, c_maf_cps_sp_dec_vap_chk);
        } else {
            unsigned sp;

            t_vap_chk++;
            sp = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_maf_cps_sp_vap_chk__near), diagcp_vol_cor);
            if (sp > flow_sp_cps_vap_chk)
                flow_sp_cps_vap_chk = Sat_Add_U16_FFFF(flow_sp_cps_vap_chk, c_maf_cps_sp_inc_vap_chk);
            else
                flow_sp_cps_vap_chk = sp;
        }
        c = Sat_Sub_S16(lam_0_cp_vap_chk, lam_bank_1_lam_up_ti_lam);
        if (c <= c_lam_cor_min_vap_chk)
            lam_dif_cp_vap_chk = Sat_Sub_S16(c, c_lam_cor_min_vap_chk);
        else if (c > c_lam_cor_max_vap_chk)
            lam_dif_cp_vap_chk = Sat_Sub_S16(c, c_lam_cor_max_vap_chk);
        q = Div_Q16_Round(Mul_S16_Hi(lam_dif_cp_vap_chk, maf_dly_mmv), c_fuel_fac_cp);
        fuel_flow_cp_vap_chk = (int)Sat_Add_U16(fuel_flow_add_ad_dly >> 1, (unsigned)(q >> 1));
        if (fuel_flow_cp_vap_chk <= 0 || maf_cps_dly_2_mmv == 0) {
            cl_vap_chk = 0;
        } else {
            unsigned r = Div_Frac_U16_Q16((unsigned)(fuel_flow_cp_vap_chk >> 2), maf_cps_dly_2_mmv);

            cl_vap_chk = r < c_cl_max_cp ? r : c_cl_max_cp;
        }
        k = Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_cl_crlc_ramp_open_vap_chk__near), n_32, ZS_U8(maf_word_byte_1_));
        cl_mmv_vap_chk = Interp_U16(cl_mmv_vap_chk, cl_vap_chk, k);
        if (t_dtp_grd_vap_chk == 0) {
            cl_mmv_vap_chk_grd = Sat_Sub_U16(cl_vap_chk, cl_vap_chk_tmp);
            cl_mmv_vap_chk_grd_sum = Sat_Add_U16_FFFF(cl_mmv_vap_chk_grd_sum, cl_mmv_vap_chk_grd);
            cl_vap_chk_tmp = cl_vap_chk;
            t_dtp_grd_vap_chk = c_t_dtp_grd_vap_chk;
        } else {
            t_dtp_grd_vap_chk--;
        }
        if (TST(NOK, 8)) {
            if (TST(NOK, 2) || TST(ACT, 5)) {
                _putbit(1, NOK, 7);
                intr_state_diagcp |= 0x400;
            } else {
                diagcp_dia_mod_6 = diagcp_dia;
                leak8(0);
                intr_state_diagcp |= 0x2000;
                if (TRIP(0) == 3)
                    both(OTHERS(0));
                if (TRIP(2) != 0) {
                    leak8(2);
                    both(OTHERS(2));
                }
                if (TRIP(1) != 0) {
                    leak8(1);
                    both(OTHERS(1));
                } else {
                    both(LEAK_BIT(1));
                }
            }
            if (TST(NOK, 7)) {
                DiagCP_SetFaultState(0);
            } else {
                sum_inc();
                DiagCP_SetFaultState(2);
            }
        }
    }
    flow_sp_cps_ext = flow_sp_cps_vap_chk;
}

/* state 15: the vapour check's start */
void _near DiagCP_VapCheck(void)
{
    maf_base(0x20C);
    _putbit(0, RATIO2, 5);
    if (!TST(NOK, 9) && !TST(NOK, 10)) {
        _putbit(1, RATIO2, 8);
        _putbit(0, RATIO2, 9);
        _putbit(1, NOK, 9);
        _putbit(0, NOK, 10);
        STEP_TMR = c_t_dly_vap_chk;
        return;
    }
    if (!TST(NOK, 10))
        return;
    stop();
    state_diagcp = 14;
    t_vap_chk = 0;
    flow_sp_cps_vap_chk = 0;
    _putbit(0, NOK, 8);
    lam_dif_cp_vap_chk = 0;
    fuel_flow_cp_vap_chk = 0;
    cl_vap_chk = 0;
    cl_vap_chk_tmp = 0;
    t_dtp_grd_vap_chk = c_t_dtp_grd_vap_chk;
    cl_mmv_vap_chk = 0;
    cl_mmv_vap_chk_grd = 0;
    cl_mmv_vap_chk_grd_sum = 0;
    _putbit(1, ACT, 3);
    lam_0_cp_vap_chk = lam_bank_1_lam_up_lam_mv;
}

/* the noise too high: the diagnosis aborted */
void _near DiagCP_Noise_Abort(void)
{
    fault(0x20, 0);
    cdn_dtp_noise_state_diag = 2;
}

/* the table's entry for states 11-13 (nothing to do) */
void _near DiagCP_State_Nop(void)
{
}

void DiagCP_State_Dispatch(void)
{
    unsigned char r;

    if (state_diagcp != 13 && state_diagcp != 0 && state_diagcp != 11)
        t_diagcp++;
    if (state_diagcp == 11) {
        if (idle()) {
            start(c_t_dly_3_diagcp);
            return;
        }
        if (!TST(RATIO2, 9))
            return;
        stop();
        _putbit(0, RATIO2, 10);
        intr_state_diagcp &= 0xFFFD;
        state_diagcp = 0;
        return;
    }
    if (state_diagcp == 12) {
        _putbit(0, NOK, 4);
        _putbit(0, NOK, 5);
        ZS_U16(tmr_fac_slop_mmv_diagcp) = 0;
        maf_base(0x20C);
        _putbit(0, RATIO2, 5);
        if (flow_sp_cps_ext > 0) {
            flow_sp_cps_ext = Sat_Sub_U16(flow_sp_cps_ext, c_maf_cps_sp_dec_diagcp);
            return;
        }
        flow_sp_cps_ext = 0;
        _putbit(1, ACT, 4);
        DiagCP_SetFaultState((ZS_U8(dtc_done_cp_3) & 0x10) || (ZS_U8(dtc_done_cp_2) & 0x10) ? 2 : 0);
        return;
    }
    r = DiagCP_IntrState();
    cdn_state_diagcp = r;
    if (r == 1) {
        fault(0x4000, 0);
        return;
    }
    if (r == 2) {
        fault(1, 2);
        return;
    }
    switch (state_diagcp) {
    case 1: DiagCP_St0_Precond(); break;
    case 2: DiagCP_St1(); break;
    case 3: DiagCP_St2(); break;
    case 4: DiagCP_St3(); break;
    case 5: DiagCP_St4(); break;
    case 6: DiagCP_St5(); break;
    case 7: DiagCP_St6(); break;
    case 8: DiagCP_St7_EvacLeakMeas(); break;
    case 9: DiagCP_St8(); break;
    case 10: DiagCP_St9_ModelEval(); break;
    case 14: DiagCP_VapCheck_Fault(); break;
    case 15: DiagCP_VapCheck(); break;
    default: break;
    }
}

/* the diagnosis' flags back to idle */
static void idle_flags(void)
{
    _putbit(0, RATIO2, 6);
    _putbit(0, RATIO2, 7);
    _putbit(0, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(0, lv_act_diagcps, 3);
    _putbit(0, RATIO2, 10);
}

void _near DiagCP_SetFaultState(unsigned char r)
{
    if (!TST(state_out_req, 9))
        ZS_U16(maf_pwm_cmp) = (unsigned)(((unsigned long)ZS_U16(maf_pwm_base) * 0x20CU) >> 16);
    _putbit(0, RATIO2, 5);
    if (cl_mmv < c_cl_mmv_pl_diagcp && rel_flow_cps > c_rel_flow_min_cp_diagcp)
        t_pl_diagcp = c_t_1_pl_diagcp;
    else
        t_pl_diagcp = c_t_2_pl_diagcp;
    _putbit(0, lv_act_diagcps, 3);
    _putbit(0, RATIO2, 8);
    _putbit(0, RATIO2, 9);
    _putbit(0, NOK, 9);
    _putbit(0, NOK, 10);
    ZS_U16(tmr_step_diagcp) = 0;
    _putbit(1, RATIO2, 6);
    _putbit(0, RATIO2, 7);
    if (r == 2) {
        if (conf_diagcp == 2) {
            r = 0;
        } else {
            state_diagcp = 13;
            idle_flags();
        }
    }
    if (r == 0 || r == 1) {
        intr_state_diagcp |= 2;
        state_diagcp = 11;
        _putbit(0, NOK, 2);
    }
    if (eol_state_diagcp == 1) {
        eol_state_diagcp = 2;
        idle_flags();
        intr_state_diagcp &= 0xFFFD;
        state_diagcp = 0;
        _putbit(0, NOK, 2);
        ZS_U16(tmr_dly_eol_diagcp) = c_t_dly_eol_diagcp;
        _putbit(1, NOK, 1);
    }
}

unsigned long _near DiagCP_Calc_DtpDyw(unsigned lim)
{
    unsigned char r;

    dtp_mv_dyw = (dtp_sword >> 1) + ((int)ZS_U16(dtp_sword_old) >> 1);
    dtp_dif_dyw = Sat_Sub_S16(dtp_mv_dyw, dtp_sword);
    if (Abs_S16(dtp_dif_dyw) < lim) {
        _putbit(1, RATIO2, 15);
        r = 1;
    } else {
        _putbit(0, RATIO2, 15);
        r = 0;
    }
    return (unsigned long)lim << 16 | r;
}
