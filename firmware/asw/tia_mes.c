/*
 * Intake air temperature: tia_mes from the sensor's voltage, its range and
 * gradient diagnoses (the substitute value while the fault is set), the
 * start value, and the plausibility diagnosis against the coolant
 * temperature after a cold soak (the spread of tia since start against a
 * minimum while driving slowly).
 *
 * Split from tia.a66, which keeps Acq_TCO_Mes: that one leaves R8/R9 set
 * and jumps into sub.a66's arms that pop its registers. A near function
 * (vs_seq.a66 calls it with CALLA), so it sits next to tia.a66 in the
 * layout. Its caller reads nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Acq_TIA_Mes(void) __asm__("ACQ_TIA_MES");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ISA lv_n_max_isa_err

/* the range DTC (P0110 family, record 0D15CH) with the result set before */
static void tia_dtc(void)
{
    DTC_Update_Debounced(0xD15C, 0x530A, c_abc_inc_tia, c_abc_max_tia);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 10);
    if (ZS_U8(g_d166) & 0x20)
        ZS_U16(dtc_grp_maf_dif) &= 0xFBFF;
}

static _Bool any_err(void)
{
    return TST(lv_cam_err, 12) || TST(lv_cam_err, 13) || TST(lv_cam_err, 14) ||
           TST(lv_lam_lim_1_err, 0) || TST(lv_lam_lim_1_err, 1);
}

void _near Acq_TIA_Mes(void)
{
    unsigned char r;

    v_tia = (ZS_U16(lv_tco_fa86) & 0x3FF) >> 2;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_utal_kf_tal), v_tia);
    tia_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tia__vtia));
    if (tia_mes > c_tia_max_diag) {
        if (TST(sched_flags2, 14)) {
            ZS_U8(dtc_test_result) = 2;
            tia_dtc();
        }
    } else if (tia_mes < c_tia_min_diag) {
        if (TST(ISA, 4) && TST(sched_flags2, 14)) {
            ZS_U8(dtc_test_result) = 1;
            tia_dtc();
        }
    } else {
        if (TST(sched_flags2, 14))
            tia_dtc();
        if (TST(lv_cam_err, 10)) {
            _putbit(1, ISA, 7);
        } else {
            unsigned char d = tia_mes < tia ? tia - tia_mes : tia_mes - tia;

            /* a jump bigger than the gradient limit is taken the time after */
            if (!TST(ISA, 7) && d > c_tia_grd_max_diag) {
                _putbit(1, ISA, 7);
            } else {
                tia = tia_mes;
                _putbit(0, ISA, 7);
            }
        }
    }
    _putbit(ZS_U8(g_d15d) != 0, ISA, 15);
    /* the substitute value */
    if (TST(lv_cam_err, 10)) {
        if (any_err() || tco >= c_tco_diag)
            tia = c_tia_sub_tol_diag;
        else
            tia = c_tia_sub_bol_diag;
    }
    if (TST(lv_pl, 4) && TST(lv_pl, 8))
        tia_st = tia;
    if (!TST(can_fd58, 9) || !TST(sched_flags2, 14))
        return;

    /* plausibility: the timers since the coolant passed its threshold and
       since driving */
    if (tco > c_tco_tia_plaus) {
        if (ZS_U16(g_cdce) == 0)
            ZS_U16(g_cdce) = 0;
        else
            ZS_U16(g_cdce)--;
    } else {
        ZS_U16(g_cdce) = c_t_tco_min_tia_plaus;
    }
    if (vs > c_vs_min_tia_plaus) {
        if (ZS_U8(lv_tco_c356) == 0)
            ZS_U8(lv_tco_c356) = 0;
        else
            ZS_U8(lv_tco_c356)--;
    }
    if (Get_IP_Word_2D_Table_DWord_YByte((const struct ip2d *)0x4C76U, tia_st) < t_is)
        _putbit(1, ISA, 10);
    if (!TST(lv_cam_err, 10) && !TST(lv_cam_err, 7) && !TST(lv_cam_err, 8) && !TST(lv_cam_err, 12) &&
        !TST(lv_lam_lim_1_err, 1) && !TST(lv_cam_err, 13) && !TST(lv_cam_err, 14) &&
        !TST(lv_lam_lim_1_err, 0) && t_ast > c_t_tia_plaus && TST(ISA, 10) &&
        (int)tco - (int)tco_st > (int)c_tco_dif_tia_plaus - 0x40 && ZS_U16(g_cdce) == 0 &&
        ZS_U8(lv_tco_c356) == 0)
        _putbit(1, ISA, 5);
    else
        _putbit(0, ISA, 5);
    if (tia < tia_min_tia_plaus_diag)
        tia_min_tia_plaus_diag = tia;
    else if (tia > tia_max_tia_plaus_diag)
        tia_max_tia_plaus_diag = tia;

    if (!TST(ISA, 5) || vs >= c_vs_tia_plaus) {
        ZS_U8(g_c355) = c_t_vs_tia_plaus;
        return;
    }
    if (ZS_U8(g_c355) > 1) {
        ZS_U8(g_c355)--;
        return;
    }
    ZS_U8(g_c355) = 0;
    r = 0;
    if ((unsigned char)subtract_r12_r13_negate_if_not_rets_r4(tia, tia_st) < c_tia_plaus_diag) {
        unsigned char spread = subtract_r12_r13_negate_if_not_rets_r4(tia_max_tia_plaus_diag,
                                                                      tia_min_tia_plaus_diag);

        if (spread < Get_IP_Byte_2D_Table_DWord_YByte((const struct ip2d *)0x4C6EU, tia_st))
            r = 8;
    }
    ZS_U8(dtc_test_result) = r;
    DTC_Update_Debounced(0xD16A, 0x5320, c_abc_inc_tia_plaus_diag, c_abc_max_tia_plaus_diag);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 11);
    if (ZS_U8(lv_tco_d174) & 0x20)
        ZS_U16(dtc_grp_maf_dif) &= 0xF7FF;
    if (!TST(ISA, 11) && ((unsigned char)Div_Ratio_U8_Sat(c_abc_max_tia_plaus_diag, c_abc_inc_tia_plaus_diag) >> 1))
        _putbit(1, ISA, 11);
}
