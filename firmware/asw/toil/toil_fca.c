/*
 * Oil temperature: acquisition (toil_mes from the sensor voltage, toil
 * ramped onto it, or the model's when the sensor is faulty) and its DTCs:
 * the range (record 0D5AEH), stuck (0D5BCH: the measured spread too small
 * where the model's has grown and the thermostat opened), the two
 * plausibility checks against the model and coolant (0D5D8H low, 0D5CAH
 * high) and their summary (0D5E6H). lv_err_pres_mwss bit 13: the stuck
 * diagnosis done (or abandoned) this drive. Replaces toil_fca.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Acq_TOIL_2(void) __asm__("ACQ_TOIL_2");
void Reset_toil_mes_max_diag_fca(void) __asm__("RESET_TOIL_MES_MAX_DIAG_FCA");
void Diag_TOIL(void) __asm__("DIAG_TOIL");
void Reset_state_rbm_toil_stuck_374(void) __asm__("RESET_STATE_RBM_TOIL_STUCK_374");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define bus lv_can_bus_off_err
#define mwss lv_err_pres_mwss
#define mdl toil_mdl_byte_3_
#define peak ZS_U8(g_c26f)
#define result ZS_U8(dtc_test_result)
#define grp_can ZS_U16(dtc_st_grp_can)

void Acq_TOIL_2(void)
{
    ZS_U16(g_c97c) = ZS_U16(g_fa76) & 0x3FF;
    v_toil = ZS_U16(g_c97c) >> 2;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_v_toil__ip_toil), ZS_U16(g_c97c));
    toil_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_toil__v_toil));
    if (mdl > peak)
        peak = mdl;
    if (TST(bus, 9) || TST(bus, 12) || TST(bus, 11) || (TST(bus, 10) && TST(mwss, 13)))
        toil = mdl;
    else
        toil = Ramp_Toward_U16(toil_mes, toil, c_toil_grd_max);
    toil_max = peak;
}

void Reset_toil_mes_max_diag_fca(void)
{
    toil_mes_max_diag = toil_mes;
    toil_mes_min_diag = toil_mes;
    toil_mdl_max_diag = mdl;
    toil_mdl_min_diag = mdl;
    toil_mdl_dif_diag = 0;
    toil_mes_dif_diag = 0;
    _putbit(0, mwss, 13);
}

/* the range DTC */
static void dtc_range(void)
{
    DTC_Update_Debounced(0xD5AE, 0x59D4, c_abc_inc_toil, c_abc_max_toil);
    _putbit(TST(dtc_status_work, 6), bus, 9);
    if (ZS_U8(dtc_done_toil) & 0x20)
        grp_can &= 0xFDFF;
}

static void range(void)
{
    if (toil_mes > c_toil_max_diag) {
        if (tco < c_tco_max_toil_diag && !TST(lv_cam_err, 12)) {
            result = 2;
            dtc_range();
        }
    } else if (toil_mes < c_toil_min_diag) {
        /* too cold, unless the coolant is too (after the start time) */
        if (t_ast > c_t_tco_toil_diag || (tco >= c_tco_min_toil_diag && !TST(lv_cam_err, 12))) {
            result = 1;
            dtc_range();
        }
    } else {
        dtc_range();
    }
    _putbit(ZS_U8(dtc_toil_sub) != 0, mwss, 14);
}

/* the spread of the measured and the modelled temperature this drive */
static void spreads(void)
{
    if (toil_mes < toil_mes_min_diag)
        toil_mes_min_diag = toil_mes;
    else if (toil_mes > toil_mes_max_diag)
        toil_mes_max_diag = toil_mes;
    toil_mes_dif_diag = sub_r12_13_ret_r4(toil_mes_max_diag, toil_mes_min_diag);
    if (mdl < toil_mdl_min_diag)
        toil_mdl_min_diag = mdl;
    else if (mdl > toil_mdl_max_diag)
        toil_mdl_max_diag = mdl;
    toil_mdl_dif_diag = sub_r12_13_ret_r4(toil_mdl_max_diag, toil_mdl_min_diag);
}

static void stuck(void)
{
    if (tco_st >= c_tco_st_max_toil_stuck_diag || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4))
        return;
    if (!TST(can_fd58, 9) || !TST(sched_flags2, 14) || TST(mwss, 13)) {
        _putbit(1, mwss, 13);
        return;
    }
    if (TST(lv_cam_err, 12) || TST(lv_lam_lim_1_err, 1) || TST(lv_lam_lim_1_err, 0) ||
        TST(bus, 9) || TST(bus, 12) || TST(bus, 11)) {
        ZS_U16(dtc_grp_toil) &= 0xFBFF;
        _putbit(1, mwss, 13);
        return;
    }
    spreads();
    if (Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x485C), tco_st) >= toil_mdl_dif_diag)
        return;
    if (tco_sub_byte_1_ <= c_tco_th_open && tco_mes <= c_tco_th_open)
        return;
    result = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x4864), tco_st) > toil_mes_dif_diag ? 8 : 0;
    DTC_Update_Debounced_OBD(0xD5BC, 0x59EA, CAL_U8(c_inc_toil_stuck), CAL_U8(c_max_toil_stuck));
    _putbit(TST(dtc_status_work, 6), bus, 10);
    if (ZS_U8(dtc_done_toil_stuck) & 0x20)
        grp_can &= 0xFBFF;
    _putbit(1, mwss, 13);
}

static void plaus(void)
{
    if (!TST(can_fd58, 9) || !TST(sched_flags2, 14) || TST(lv_cdn_diag_maf_dif_ch_int, 11) ||
        TST(lv_pl, 4) || TST(lv_cam_err, 12) || TST(lv_lam_lim_1_err, 1) || TST(lv_cam_err, 13) ||
        TST(lv_cam_err, 14) || TST(mwss, 5) || TST(bus, 9) || TST(bus, 10))
        return;
    result = tco_st < c_tco_st_min_toil_plaus_l && mdl > c_toil_mdl_plaus_diag_l &&
             toil_mes < c_toil_min_diag_cam_dif_ivvt ? 8 : 0;
    DTC_Update_Debounced_OBD(0xD5D8, 0x5A16, c_abc_inc_toil_plaus_l, c_abc_max_toil_plaus_l);
    _putbit(TST(dtc_status_work, 6), bus, 12);
    if (ZS_U8(dtc_done_toil_plaus_l) & 0x20)
        grp_can &= 0xEFFF;
    result = tco < c_tco_min_toil_plaus_h && toil_mes > c_toil_max_diag_cam_dif_ivvt ? 8 : 0;
    DTC_Update_Debounced_OBD(0xD5CA, 0x5A00, c_abc_inc_toil_plaus_h, c_abc_max_toil_plaus_h);
    _putbit(TST(dtc_status_work, 6), bus, 11);
    if (ZS_U8(dtc_done_toil_plaus_h) & 0x20)
        grp_can &= 0xF7FF;
}

void Diag_TOIL(void)
{
    if (TST(can_fd58, 9) && TST(sched_flags2, 14))
        range();
    stuck();
    plaus();
    result = TST(bus, 10) || TST(bus, 12) || TST(bus, 11) ? 8 : 0;
    DTC_Update_Immediate(0xD5E6, 0x5A2C);
    _putbit(TST(dtc_status_work, 6), bus, 13);
    if (ZS_U8(dtc_done_toil_rat) & 0x20)
        grp_can &= 0xDFFF;
}

void Reset_state_rbm_toil_stuck_374(void)
{
    state_rbm_toil_stuck = 0;
    rate_rbm_toil_stuck = 0xFFFF;
}
