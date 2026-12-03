/*
 * Crank signal: the crank DTC (record 0D116H) with its debounce counter
 * crank_tim_0 (up on errors, down when clean, held near half on a cam
 * fault), the limp-home request, the tooth-error flags (lv_crk_tooth_err
 * bits 6-10) and the cam segment counters. Replaces crk.a66. The
 * assembly's BMOVN PSW.6, PSW.3 after a byte load is a test for nonzero;
 * no caller reads USR0 or registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_Dc341_CamErr(void) __asm__("SET_DC341_CAMERR");
void Reset_Dfaae_b84(void) __asm__("RESET_DFAAE_B84");
void Diag_DTC_dd116(void) __asm__("DIAG_DTC_DD116");
void Set_lv_crk_tooth_err(void) __asm__("SET_LV_CRK_TOOTH_ERR");
void Dec_Dc346_SegCtr(void) __asm__("DEC_DC346_SEGCTR");
void Reset_Df627_d54(void) __asm__("RESET_DF627_D54");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void _near Diag_DTC_dd124(void) __asm__("DIAG_DTC_DD124");
void _near Calc_Crank_Tooth_Pattern(void) __asm__("CALC_CRANK_TOOTH_PATTERN");
void _near Snapshot_Cam_Edge_Ctr(void) __asm__("SNAPSHOT_CAM_EDGE_CTR");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err lv_crk_tooth_err
#define ctr ZS_U8(crank_tim_0)
#define tim6 ZS_U8(crank_tim_6)
#define tim18 ZS_U8(crank_tim_18)
#define faaf ZS_U8(diag_faaf)
#define lih ZS_U8(diag_f5cf)

void Set_Dc341_CamErr(void)
{
    if (TST(lv_cam_err, 5))
        ctr = c_abc_max_crk >> 1;
}

void Reset_Dfaae_b84(void)
{
    ZS_U16(crank_tim_18) = 0;
    _putbit(0, err, 7);
}

static void dtc(void)
{
    DTC_Update_Immediate(0xD116, 0x529C);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 5);
    if (ZS_U8(diag_d120) & 0x20)
        ZS_U16(dtc_grp_maf_dif) &= 0xFFDF;
}

/* the debounce counter: up by one with the engine stopping, by
   c_abc_inc_crk (or one) on an error, down by one when clean */
static void count(void)
{
    int errors = faaf >= 2 || tim18 >= 2;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4)) {
        if (errors)
            ctr = Sat_Add_U8(ctr, 1);
    } else if (faaf == 0 && tim18 == 0) {
        ctr = sub_r12_13_ret_r4(ctr, 1);
    } else if (errors) {
        ctr = Sat_Add_U8(ctr, c_abc_inc_crk != 0 ? c_abc_inc_crk : 1);
    }
    if (faaf != 0 || tim18 != 0) {
        ZS_U16(crank_tim_18) = 0;
        _putbit(1, err, 7);
    } else {
        _putbit(0, err, 7);
    }
}

void Diag_DTC_dd116(void)
{
    if (!TST(can_fd58, 9) || TST(err, 9))
        return;
    if (!TST(sched_flags2, 14)) {
        lih = 1;
        return;
    }
    lih = cam_err_lih != 0 || TST(lv_cam_err, 6) || !TST(lv_cam_ad_avl_nvmy_ivvt, 1) || lc_ena_crk_lih == 0;
    if (tim6 != 0) {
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
    _putbit(tim6 != 0 && lih == 0, err, 8);
}

void Set_lv_crk_tooth_err(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    Diag_DTC_dd116();
    if (TST(err, 10)) {
        Diag_DTC_dd124();
        Calc_Crank_Tooth_Pattern();
    } else {
        _putbit(1, err, 10);
        Snapshot_Cam_Edge_Ctr();
        ZS_U8(crank_tim_1) = cam_1_psn_av >> 4;
    }
}

void Dec_Dc346_SegCtr(void)
{
    if (!TST(lv_pl, 2))
        ZS_U8(diag_c346) = c_seg_cam_lih_diag;
    else if (ZS_U8(diag_c346) != 0)
        ZS_U8(diag_c346)--;
}

void Reset_Df627_d54(void)
{
    ZS_U8(lv_sched_diag_inh) &= 0xEF;
    ZS_U8(diag_c346) = c_seg_cam_lih_diag;
    ZS_U8(diag_c340) = (c_abc_max_cam >> 1) + 1;
    _putbit(0, err, 10);
    _putbit(0, err, 6);
    ZS_U8(cam_fall_av_z) = cam_fall_av;
    ZS_U8(cam_rise_av_z) = cam_rise_av;
}
