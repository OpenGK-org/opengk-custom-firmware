/*
 * Oil temperature: acquisition (toil_mes from the sensor voltage, toil
 * ramped onto it, or the model's when the sensor is faulty) and its DTCs:
 * the range (record 0D5AEH), stuck (0D5BCH: the measured spread too small
 * where the model's has grown and the thermostat opened), the two
 * plausibility checks against the model and coolant (0D5D8H low, 0D5CAH
 * high) and their summary (0D5E6H). flags_fd18 bit 13: the stuck
 * diagnosis done (or abandoned) this drive. Replaces toil_fca.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/toil/toil.h"
#include "bits.h"

#define bus lv_can_bus_off_err
#define mdl toil_mdl_byte_3_
#define peak ZS_U8(toil_mdl_max)
#define result ZS_U8(dtc_test_result)
#define ncpl_5 ZS_U16(dtc_ncpl_5_)

void Acq_TOIL_2(void)
{
    ZS_U16(v_toil_adc) = ZS_U16(adc_toil) & 0x3FF;
    v_toil = ZS_U16(v_toil_adc) >> 2;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_v_toil__ip_toil), ZS_U16(v_toil_adc));
    toil_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_toil__v_toil));
    if (mdl > peak)
        peak = mdl;
    if (TST(bus, 9) || TST(bus, 12) || TST(bus, 11) || (TST(bus, 10) && FLAG(lv_toil_stuck_diag_end)))
        toil = mdl;
    else
        toil = Ramp_Toward_U16(toil_mes, toil, c_toil_grd_max);
    toil_max = peak;
}

void Reset_toil_mes_max_diag(void)
{
    toil_mes_max_diag = toil_mes;
    toil_mes_min_diag = toil_mes;
    toil_mdl_max_diag = mdl;
    toil_mdl_min_diag = mdl;
    toil_mdl_dif_diag = 0;
    toil_mes_dif_diag = 0;
    PUTFLAG(0, lv_toil_stuck_diag_end);
}

/* the range DTC */
static void dtc_range(void)
{
    DTC_Update_Debounced(dtc_rec_toil__addr, DTC_DESC(DTC_ID_0x59_P0197_P0198_TOIL), c_abc_inc_toil, c_abc_max_toil);
    _putbit(TST(dtc_status_work, 6), bus, 9);
    if (ZS_U8(dtc_done_toil) & 0x20)
        ncpl_5 &= 0xFDFF;
}

static void range(void)
{
    if (toil_mes > c_toil_max_diag) {
        if (tco < c_tco_max_toil_diag && !FLAG(lv_tco_err)) {
            result = 2;
            dtc_range();
        }
    } else if (toil_mes < c_toil_min_diag) {
        /* too cold, unless the coolant is too (after the start time) */
        if (t_ast > c_t_tco_toil_diag || (tco >= c_tco_min_toil_diag && !FLAG(lv_tco_err))) {
            result = 1;
            dtc_range();
        }
    } else {
        dtc_range();
    }
    PUTFLAG(ZS_U8(dtc_toil_sub) != 0, lv_toil_det_err);
}

/* the spread of the measured and the modelled temperature this drive */
static void spreads(void)
{
    if (toil_mes < toil_mes_min_diag)
        toil_mes_min_diag = toil_mes;
    else if (toil_mes > toil_mes_max_diag)
        toil_mes_max_diag = toil_mes;
    toil_mes_dif_diag = Sat_Sub_U8(toil_mes_max_diag, toil_mes_min_diag);
    if (mdl < toil_mdl_min_diag)
        toil_mdl_min_diag = mdl;
    else if (mdl > toil_mdl_max_diag)
        toil_mdl_max_diag = mdl;
    toil_mdl_dif_diag = Sat_Sub_U8(toil_mdl_max_diag, toil_mdl_min_diag);
}

static void stuck(void)
{
    if (tco_st >= c_tco_st_max_toil_stuck_diag || FLAG(lv_es) || FLAG(lv_st))
        return;
    if (!FLAG(lv_igk) || !FLAG(lv_cdn_vb_min_diag) || FLAG(lv_toil_stuck_diag_end)) {
        PUTFLAG(1, lv_toil_stuck_diag_end);
        return;
    }
    if (FLAG(lv_tco_err) || FLAG(lv_tco_plaus_err) || FLAG(lv_tco_grd_err) ||
        TST(bus, 9) || TST(bus, 12) || TST(bus, 11)) {
        ZS_U16(dtc_nena_5_) &= 0xFBFF;
        PUTFLAG(1, lv_toil_stuck_diag_end);
        return;
    }
    spreads();
    if (Get_IP_Byte_2D_Table_DWord_YByte(IP2D(ip2d_toil_mdl_dif_min_diag__near), tco_st) >= toil_mdl_dif_diag)
        return;
    if (tco_sub_byte_1_ <= c_tco_th_open && tco_mes <= c_tco_th_open)
        return;
    result = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(ip2d_toil_mes_dif_min_diag__near), tco_st) > toil_mes_dif_diag ? 8 : 0;
    DTC_Update_Debounced_OBD(dtc_rec_toil_stuck__addr, DTC_DESC(DTC_ID_0x5A_TOIL_STUCK), CAL_U8(c_inc_toil_stuck), CAL_U8(c_max_toil_stuck));
    _putbit(TST(dtc_status_work, 6), bus, 10);
    if (ZS_U8(dtc_done_toil_stuck) & 0x20)
        ncpl_5 &= 0xFBFF;
    PUTFLAG(1, lv_toil_stuck_diag_end);
}

static void plaus(void)
{
    if (!FLAG(lv_igk) || !FLAG(lv_cdn_vb_min_diag) || FLAG(lv_es) ||
        FLAG(lv_st) || FLAG(lv_tco_err) || FLAG(lv_tco_plaus_err) || FLAG(lv_tco_stuck_err) ||
        FLAG(lv_tco_stuck_rng_err) || FLAG(lv_err_th_det) || TST(bus, 9) || TST(bus, 10))
        return;
    result = tco_st < c_tco_st_min_toil_plaus_l && mdl > c_toil_mdl_plaus_diag_l &&
             toil_mes < c_toil_min_diag_cam_dif_ivvt ? 8 : 0;
    DTC_Update_Debounced_OBD(dtc_rec_toil_plaus_l__addr, DTC_DESC(DTC_ID_0x5C_TOIL_PLAUS_L), c_abc_inc_toil_plaus_l, c_abc_max_toil_plaus_l);
    _putbit(TST(dtc_status_work, 6), bus, 12);
    if (ZS_U8(dtc_done_toil_plaus_l) & 0x20)
        ncpl_5 &= 0xEFFF;
    result = tco < c_tco_min_toil_plaus_h && toil_mes > c_toil_max_diag_cam_dif_ivvt ? 8 : 0;
    DTC_Update_Debounced_OBD(dtc_rec_toil_plaus_h__addr, DTC_DESC(DTC_ID_0x5B_TOIL_PLAUS_H), c_abc_inc_toil_plaus_h, c_abc_max_toil_plaus_h);
    _putbit(TST(dtc_status_work, 6), bus, 11);
    if (ZS_U8(dtc_done_toil_plaus_h) & 0x20)
        ncpl_5 &= 0xF7FF;
}

void Diag_TOIL(void)
{
    if (FLAG(lv_igk) && FLAG(lv_cdn_vb_min_diag))
        range();
    stuck();
    plaus();
    result = TST(bus, 10) || TST(bus, 12) || TST(bus, 11) ? 8 : 0;
    DTC_Update_Immediate(dtc_rec_toil_rat__addr, DTC_DESC(DTC_ID_0x5D_P0196_TOIL_RAT));
    _putbit(TST(dtc_status_work, 6), bus, 13);
    if (ZS_U8(dtc_done_toil_rat) & 0x20)
        ncpl_5 &= 0xDFFF;
}

void Reset_state_rbm_toil_stuck(void)
{
    state_rbm_toil_stuck = 0;
    rate_rbm_toil_stuck = 0xFFFF;
}
