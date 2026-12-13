/*
 * The main relay's diagnosis over the CAN bus-off state (Diag_CAN_BusOff,
 * DTC 0D568H: the relay on P6.6 switched as the ignition and the bus
 * require, its delay, test and threshold counters rly_bo_dly/_c2b2/_c2b3
 * against the calibration, lv_can_bus_off_err bit 4), the thermostat's
 * P0128 (Diag_DTC_P0128, record 0D1CCH, called by th_thermostat.c: the
 * faults that inhibit it, then the coolant temperature against its
 * minimum once the thermostat's diagnosis runs), and the CCP's helpers: the seed (a constant, 54454544H; it sets
 * lv_ch bit 2), the key checks for CAL (unless bl_selftest bit 14), DAQ and
 * PGM and SELECT_CAL_PAGE's (always 1), ADDRSEL2's setting on CAL's unlock.
 *
 * All far. Callers read R4 (R4:R5 CCP_Seed's, which the
 * assembly left as 54454544H) or nothing (tools/callers.py). Replaces
 * comm_ret.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

#define U8 ZS_U8          /* aliases: ZS_ pastes the name unexpanded */
#define U16 ZS_U16
#define P6 ZS_SFR16(P6_FFCC)
#define RELAY 6                                         /* P6.6, the main relay */
#define DELAY U8(rly_bo_dly)
#define TEST U8(rly_bo_test)
#define COUNT U8(rly_bo_thd)

/* the bus-off DTC: debounced, its state in lv_can_bus_off_err bit 4 */
static void bus_off_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_p0560__addr, DTC_DESC(DTC_ID_0x54_P0560_SYSTEM_VOLTAGE), 1, 1);
    _putbit(TST(dtc_status_work, 6), U16(lv_can_bus_off_err), 4);
    if (U8(dtc_done_p0560) & 0x20)
        U16(dtc_ncpl_5_) &= 0xFFEF;
}

void Diag_CAN_BusOff(void)
{
    if (!FLAG(lv_igk) && TST(U16(lv_iga_dif_max_er), 6) && U8(pwl_dly_ctr) <= 1) {
        /* the ignition off, the bus off: the relay held while the delay runs */
        if (TST(lv_im_p6_p4, 6)) {
            _putbit(0, lv_im_p6_p4, 6);
            if (!TST(U16(state_out_req), 0))
                _putbit(1, P6, RELAY);
            Reset_Rly_Main_Diag();
        }
        if (!TST(U16(lv_er_carb_b4), 13))
            return;
        if (DELAY != 0) {
            DELAY--;
            return;
        }
        if (U8(vb) > c_vb_rly_main_diag)
            COUNT++;
        if (TEST != 0) {
            TEST--;
            return;
        }
        if (COUNT >= c_t_thd_rly_main_diag) {
            U8(dtc_test_result) = 1;
            bus_off_dtc();
        } else if (!(U8(dtc_rec_p0560) & 2)) {
            bus_off_dtc();
        }
        if (U8(pwl_dly_ctr) != 0)
            U8(pwl_dly_ctr)--;
        _putbit(0, U16(lv_er_carb_b4), 13);
        Reset_Rly_Main_Diag();
        return;
    }

    if (!TST(lv_im_p6_p4, 6)) {
        _putbit(1, lv_im_p6_p4, 6);
        if (!TST(U16(state_out_req), 0))
            _putbit(0, P6, RELAY);
        Reset_Rly_Main_Diag();
    } else if (TST(P6, RELAY)) {
        _putbit(1, lv_im_p6_p4, 6);
        if (!TST(U16(state_out_req), 0))
            _putbit(0, P6, RELAY);
    } else if (TST(U16(dtc_rly_cond2), 15) || TST(dtc_rly_cond1, 15)) {
        _putbit(0, U16(dtc_rly_cond2), 15);
        _putbit(0, dtc_rly_cond1, 15);
        _putbit(1, P6, RELAY);
    }
    if (TST(U16(state_out_req), 0) || !FLAG(lv_igk) || U8(v_igk) <= c_v_igk_rly_main_diag) {
        Reset_Rly_Main_Diag();
    } else if (DELAY != 0) {
        DELAY--;
    } else {
        if (U8(vb) < c_vb_rly_main_diag)
            COUNT++;
        if (TEST != 0) {
            TEST--;
        } else {
            if (COUNT >= c_t_thd_rly_main_diag) {
                U8(dtc_test_result) = 2;
                bus_off_dtc();
            } else if (!(U8(dtc_rec_p0560) & 1)) {
                bus_off_dtc();
            }
            TEST = c_t_rly_main_diag;
            COUNT = 0;
        }
    }
    if (!TST(U16(lv_er_carb_b4), 13)) {
        U8(pwl_dly_ctr)++;
        _putbit(1, U16(lv_er_carb_b4), 13);
        U8(dtc_done_p0560) |= 0x20;
    }
}

void Reset_Rly_Main_Diag(void)
{
    DELAY = c_t_dly_rly_main_diag;
    TEST = c_t_rly_main_diag;
    COUNT = 0;
}

void Diag_DTC_P0128(void)
{
    unsigned cam = U16(lv_cam_err), igc = U16(lv_dur_igc_0_err), b4 = U16(lv_er_carb_b4);
    _Bool idle = TST(U16(lv_cdn_diag_maf_dif_ch_int), 14);

    if (!TST(U16(flags_fd18), 4))   /* lv_th_diag_act; through U16 as the assembly reads it */
        return;
    if ((cam & 0x7DAF) || TST(U16(lv_lam_lim_1_err), 0) || (igc & 0x000F) || TST(b4, 4)) {
        _putbit(1, U16(lv_er_carb_b4), 15);
        _putbit(1, U16(lv_er_carb_b4), 14);
        if (!TST(U16(lv_cdn_diag_maf_dif_ch_int), 11))
            U16(dtc_nena_1_) &= 0xFFFB;
    } else {
        _putbit(0, U16(lv_er_carb_b4), 15);
        _putbit(TST(U16(lv_cdn_diag_maf_dif_ch_int), 11), U16(lv_er_carb_b4), 14);
    }
    if (U16(state_th_diag) != 1)
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), U8(tco_st));
    if (!idle) {
        if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min__tco_st)) >= U8(tco_mes))
            return;
    } else if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min_is__tco_st)) >= U8(tco_mes)) {
        return;
    }
    if (TST(U16(flags_fd18), 5))    /* lv_err_th_det */
        U8(dtc_test_result) = 8;
    DTC_Update_Immediate(dtc_rec_p0128__addr, DTC_DESC(DTC_ID_0x12_P0128_THERMOSTAT));
    _putbit(TST(dtc_status_work, 6), U16(lv_lam_lim_1_err), 2);
    if (U8(dtc_done_p0128) & 0x20)
        U16(dtc_ncpl_1_) &= 0xFFFB;
}

unsigned long CCP_Seed(void)
{
    _putbit(1, lv_ch, 2);
    return 0x54454544UL;
}

unsigned CCP_Key_Ok_Cal(void)
{
    return (U16(bl_selftest) & 0x4000) == 0;
}

unsigned CCP_Key_Ok_Daq(void)
{
    return 1;
}

unsigned CCP_Key_Ok_Pgm(void)
{
    return 1;
}

unsigned CCP_Cal_Page_Ok(void)
{
    return 1;
}

void Set_ADDRSEL2(void)
{
    ZS_SFR16(ADDRSEL2_FE1A) = 0x0904;
}
