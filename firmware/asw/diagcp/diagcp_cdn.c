/*
 * EVAP leak diagnosis (DiagCP): its event log entry, the interruption state
 * (whether a fault, the driving state or the tank's conditions stop or
 * hold the diagnosis) and the condition check that starts it.
 *
 * Split from diagcp_intr.a66, which keeps DiagCP_State_Dispatch: its
 * `JMPI` arms end in vap.a66's L_D3586, which pops the dispatcher's R8/R9.
 * DiagCP_IntrState and DiagCP_CDN_Check are near (the dispatcher and
 * plaus_tps.c call them with CALLA), so this module sits next to
 * diagcp_intr.a66 in the layout. DiagCP_IntrState's result is read in RL4.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void Log_Event_f97a(void) __asm__("LOG_EVENT_F97A");
unsigned char _near DiagCP_IntrState(void) __asm__("DIAGCP_INTRSTATE");
void _near DiagCP_CDN_Check(void) __asm__("DIAGCP_CDN_CHECK");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define RATIO2 lv_err_maf_tps_ratio_2
#define NOK    lv_diagcp_cdn_nok

/* event 33h into the ring at 0F64EH (32 entries; full drops the oldest) */
void Log_Event_f97a(void)
{
    ZS_U16(g_f97a) = 5;
    ((unsigned char *)0xF64EU)[ZS_U8(tq_mid_wr)] = 0x33;
    ZS_U8(tq_mid_wr) = (ZS_U8(tq_mid_wr) + 1) & 0x1F;
    if (ZS_U8(tq_mid_wr) == ZS_U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        ZS_U8(tq_mid_rd) = (ZS_U8(tq_mid_rd) + 1) & 0x1F;
    }
}

/* a fault that stops the diagnosis */
static _Bool fault(void)
{
    return TST(lv_cam_err, 7) || TST(lv_cam_err, 8) || TST(lv_cam_err, 12) || TST(lv_cam_err, 13) ||
           TST(lv_cam_err, 14) || TST(lv_lam_lim_1_err, 0) || TST(lv_lam_lim_1_err, 1) ||
           TST(lv_dur_igc_0_err, 13) || TST(lv_dur_igc_0_err, 14) || TST(lv_ecu_err, 0) ||
           TST(lv_dur_igc_0_err, 15) || TST(lv_cam_err, 10) || TST(lv_cam_err, 11) ||
           TST(lv_cam_err, 0) || TST(lv_cam_err, 1) || TST(lv_lam_lim_1_err, 3) ||
           TST(lv_lam_lim_1_err, 5) || TST(lv_lam_lim_1_err, 6) || TST(lv_lam_lim_1_err, 13) ||
           TST(lv_lam_lim_1_err, 7) || TST(lv_lam_lim_1_err, 11) || TST(lv_cps_err, 4) ||
           TST(lv_cps_err, 7) || ZS_U8(g_d301) != 0 || TST(lv_cps_err, 5) || TST(lv_cps_err, 15) ||
           TST(lv_cps_err, 14) || TST(lv_cam_err, 2) || TST(lv_cam_err, 3) ||
           (lv_dur_igc_0_err & 0xFF) != 0 || TST(lv_er_carb_b4, 4);
}

/* 0 run, 1 hold, 2 stopped by a fault */
unsigned char _near DiagCP_IntrState(void)
{
    if (fault()) {
        _putbit(1, RATIO2, 13);
        ZS_U16(lv_cat_f874) &= 0xC1BF;
        return 2;
    }
    _putbit(0, RATIO2, 13);
    if (!TST(can_fd58, 12) || TST(lv_cp_set_close, 6) || !(lam_bank_1_lam_up_lam_up_carrier & 1))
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
        ZS_U16(state_diagcp_F978) = 0;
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
    if (!(eol_state_diagcp == 1 && cdn_state_diagcp == 0 && cp_state != 0 && t_ast > ZS_U16(lv_ti_cf16) &&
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
    ZS_U8(g_c39a) = 0;
    ZS_U8(g_c399) = 0;
    dtp_mv_per_sword = 0;
    t_dtp_grd_diagcp = 0;
    _putbit(0, NOK, 1);
    ZS_U16(g_f992) = 0;
    ZS_U8(g_c39c) = 0;
    _putbit(1, RATIO2, 10);
    state_diagcp = 1;
}
