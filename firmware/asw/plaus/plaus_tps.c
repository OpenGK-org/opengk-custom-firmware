/*
 * MAF/throttle plausibility in the closed loop: two monitors count their
 * conditions and the lambda corrections outside the window, and report
 * the MAF (record 0D0DEH, lv_amp_ad_rst bit 13) or throttle (0D0FAH, bit
 * 12) DTC; the purge diagnosis task group and an event log entry.
 * Replaces plaus_tps.a66. DiagCP_CDN_Check and DiagCP_Calc_ClMmv are near
 * functions in this segment (CALLA). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_MAF_TPS_Plaus_1(void) __asm__("DIAG_MAF_TPS_PLAUS_1");
void Diag_MAF_TPS_Plaus_2(void) __asm__("DIAG_MAF_TPS_PLAUS_2");
void DiagCP_Task_Group(void) __asm__("DIAGCP_TASK_GROUP");
void Log_Event_f94a(void) __asm__("LOG_EVENT_F94A");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void DiagCP_Acq_Dtp(void) __asm__("DIAGCP_ACQ_DTP");
void _near DiagCP_CDN_Check(void) __asm__("DIAGCP_CDN_CHECK");
void _near DiagCP_Calc_ClMmv(void) __asm__("DIAGCP_CALC_CLMMV");
void DiagCP_State_Dispatch(void) __asm__("DIAGCP_STATE_DISPATCH");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define amp lv_amp_ad_rst
#define err2 lv_err_maf_tps_ratio_2
#define result ZS_U8(dtc_test_result)
#define grp ZS_U16(dtc_grp_maf_dif)
#define wr ZS_U8(tq_mid_wr)
#define rd ZS_U8(tq_mid_rd)
#define HIST ((unsigned char *)0xF64EU)

static void dtc_maf(void)
{
    DTC_Update_Immediate(0xD0DE, 0x5244);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 1);
    if (ZS_U8(obd_d0e8) & 0x20)
        grp &= 0xFFFD;
}

static void dtc_tps(void)
{
    DTC_Update_Immediate(0xD0FA, 0x5270);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 3);
    if (ZS_U8(lv_maf_d104) & 0x20)
        grp &= 0xFFF7;
}

static void publish(void)
{
    ZS_U8(lv_maf_c385) = TST(amp, 12);
    ZS_U8(lv_maf_c386) = TST(amp, 13);
}

void Diag_MAF_TPS_Plaus_1(void)
{
    if (TST(amp, 15) && TST(state_lam_ctl, 0)) {
        if (sum_maf_tps_plaus_1 < c_sum_maf_tps_plaus_max)
            sum_maf_tps_plaus_1 = Add_r12_r13_Return_r4(sum_maf_tps_plaus_1, c_inc_maf_tps_plaus_1);
        if (sum_maf_tps_plaus_diag_1 < c_sum_maf_tps_plaus_max_diag_1) {
            sum_maf_tps_plaus_diag_1++;
            if (lam_bank_1_lam_up_ti_lam >= c_lam_max_ratio || lam_bank_1_lam_up_ti_lam <= c_lam_min_ratio)
                sum_lam_plaus_diag_1++;
        }
    } else if (sum_maf_tps_plaus_1 == 0) {
        sum_lam_plaus_diag_1 = 0;
        sum_maf_tps_plaus_diag_1 = 0;
        _putbit(0, err2, 4);
    } else if (TST(err2, 2)) {
        sum_maf_tps_plaus_1--;
    }
    if (!TST(err2, 2))
        return;
    if (sum_maf_tps_plaus_diag_1 >= c_sum_maf_tps_plaus_max_diag_1) {
        if (TST(amp, 13)) {
            result = 8;
            dtc_maf();
        }
        if (TST(amp, 12)) {
            result = 8;
            dtc_tps();
        }
        publish();
    } else if (sum_maf_tps_plaus_diag_1 == 0) {
        _putbit(0, amp, 12);
        _putbit(0, amp, 13);
        result = 0;
        dtc_tps();
        dtc_maf();
    } else if (sum_lam_plaus_diag_1 <= c_sum_lam_plaus_max_diag_1) {
        _putbit(1, amp, 13);
        _putbit(0, amp, 12);
    } else {
        _putbit(0, amp, 13);
        _putbit(1, amp, 12);
    }
}

void Diag_MAF_TPS_Plaus_2(void)
{
    if (TST(err2, 0) && TST(state_lam_ctl, 0)) {
        if (sum_maf_tps_plaus_2 < c_sum_maf_tps_plaus_max)
            sum_maf_tps_plaus_2 = Add_r12_r13_Return_r4(sum_maf_tps_plaus_2, c_inc_maf_tps_plaus_2);
        if (sum_maf_tps_plaus_diag_2 < c_sum_maf_tps_plaus_max_diag_2) {
            sum_maf_tps_plaus_diag_2++;
            /* the lambda correction against the MAF model's difference */
            if ((long)lam_bank_1_lam_up_ti_lam * maf_mdl_dif < 0)
                sum_lam_plaus_diag_2++;
        }
    } else if (sum_maf_tps_plaus_2 == 0) {
        sum_lam_plaus_diag_2 = 0;
        sum_maf_tps_plaus_diag_2 = 0;
        _putbit(1, err2, 4);
    } else if (TST(err2, 2)) {
        sum_maf_tps_plaus_2--;
    }
    if (TST(err2, 2) && sum_maf_tps_plaus_diag_2 >= c_sum_maf_tps_plaus_max_diag_2) {
        result = 8;
        if (sum_lam_plaus_diag_2 >= c_sum_lam_plaus_max_diag_2) {
            dtc_tps();
            _putbit(1, amp, 12);
            _putbit(0, amp, 13);
        } else {
            dtc_maf();
            _putbit(0, amp, 12);
            _putbit(1, amp, 13);
        }
    } else if (sum_maf_tps_plaus_diag_2 == 0) {
        result = 0;
        dtc_tps();
        dtc_maf();
        _putbit(0, amp, 13);
        _putbit(0, amp, 12);
    }
    publish();
}

void DiagCP_Task_Group(void)
{
    DiagCP_Acq_Dtp();
    DiagCP_CDN_Check();
    if (TST(err2, 10))
        DiagCP_State_Dispatch();
    DiagCP_Calc_ClMmv();
}

void Log_Event_f94a(void)
{
    ZS_U16(g_f94a) = 5;
    HIST[wr] = 0x32;
    wr = (wr + 1) & 0x1F;
    if (wr == rd) {
        _putbit(1, sched_flags, 2);
        rd = (rd + 1) & 0x1F;
    }
}
