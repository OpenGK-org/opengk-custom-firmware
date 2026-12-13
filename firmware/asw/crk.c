/*
 * Crank signal: the crank DTC (record 0D116H) with its debounce counter
 * abc_crk (up on errors, down when clean, held near half on a cam
 * fault), the limp-home request, the tooth-error flags (lv_crk_tooth_err
 * bits 6-10) and the cam segment counters. Replaces crk.a66. The
 * assembly's BMOVN PSW.6, PSW.3 after a byte load is a test for nonzero;
 * no caller reads USR0 or registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cam/cam.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void Set_lv_crk_tooth_err(void) __asm__("SET_LV_CRK_TOOTH_ERR");

#define err lv_crk_tooth_err
#define ctr ZS_U8(abc_crk)
#define lih_act ZS_U8(crk_lih_act)    /* running on the cam alone */
#define err_lo ZS_U8(crk_sync_err)          /* the crank handlers' sync errors, both bytes */
#define err_hi ZS_U8(crk_sync_err_byte_1_)
#define lih ZS_U8(crk_lih_inh)        /* running on the cam not allowed */

void Set_Abc_Crk_Cam_Err(void)
{
    if (TST(lv_cam_err, 5))
        ctr = c_abc_max_crk >> 1;
}

void Reset_Crk_Sync_Err(void)
{
    ZS_U16(crk_sync_err) = 0;
    _putbit(0, err, 7);
}

static void dtc(void)
{
    DTC_Update_Immediate(dtc_rec_crk__addr, DTC_DESC(DTC_ID_CRK));
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 5);
    if (ZS_U8(dtc_done_crk) & 0x20)
        ZS_U16(dtc_ncpl_0_) &= 0xFFDF;
}

/* the debounce counter: up by one with the engine stopping, by
   c_abc_inc_crk (or one) on an error, down by one when clean */
static void count(void)
{
    int errors = err_hi >= 2 || err_lo >= 2;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4)) {
        if (errors)
            ctr = Sat_Add_U8(ctr, 1);
    } else if (err_hi == 0 && err_lo == 0) {
        ctr = Sat_Sub_U8(ctr, 1);
    } else if (errors) {
        ctr = Sat_Add_U8(ctr, c_abc_inc_crk != 0 ? c_abc_inc_crk : 1);
    }
    if (err_hi != 0 || err_lo != 0) {
        ZS_U16(crk_sync_err) = 0;
        _putbit(1, err, 7);
    } else {
        _putbit(0, err, 7);
    }
}

void Diag_DTC_Crk(void)
{
    if (!TST(lv_ecu_stat, 9) || TST(err, 9))
        return;
    if (!TST(sched_flags2, 14)) {
        lih = 1;
        return;
    }
    lih = cam_err_lih != 0 || TST(lv_cam_err, 6) || !TST(lv_cam_ad_avl_nvmy_ivvt, 1) || lc_ena_crk_lih == 0;
    if (lih_act != 0) {
        crk_err_lih_req = 1;
        ctr = c_abc_max_crk;
        _putbit(1, err, 7);
    } else {
        count();
    }
    if (ctr >= c_abc_max_crk) {
        ctr = c_abc_max_crk;
        ZS_U8(dtc_test_result) = crk_tooth_det != 0 ? 8 : 4;
        dtc();
    } else if (ctr == 0) {
        dtc();
    }
    _putbit(lih_act != 0 && lih == 0, err, 8);
}

void Set_lv_crk_tooth_err(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    Diag_DTC_Crk();
    if (TST(err, 10)) {
        Diag_DTC_Cam();
        Calc_Crank_Tooth_Pattern();
    } else {
        _putbit(1, err, 10);
        Snapshot_Cam_Edge_Ctr();
        ZS_U8(cam_1_tooth_prev) = cam_1_psn_av >> 4;
    }
}

void Dec_Ctr_Seg_Cam_Lih(void)
{
    if (!TST(lv_pl, 2))
        ZS_U8(ctr_seg_cam_lih) = c_seg_cam_lih_diag;
    else if (ZS_U8(ctr_seg_cam_lih) != 0)
        ZS_U8(ctr_seg_cam_lih)--;
}

void Reset_Cam_Diag(void)
{
    ZS_U8(lv_sched_diag_inh) &= 0xEF;
    ZS_U8(ctr_seg_cam_lih) = c_seg_cam_lih_diag;
    ZS_U8(abc_cam) = (c_abc_max_cam >> 1) + 1;
    _putbit(0, err, 10);
    _putbit(0, err, 6);
    ZS_U8(cam_fall_av_z) = cam_fall_av;
    ZS_U8(cam_rise_av_z) = cam_rise_av;
}
