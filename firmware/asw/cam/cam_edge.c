/*
 * Cam edge diagnosis (record 0D124H): the edge counted once per
 * revolution and at the tooth position for the cam level (c_cam_1_edge_
 * tooth_pos/neg +/- c_cam_dyw_diag), the edge averages it then updates
 * (cam_rise_av/cam_fall_av, rounded), the debounce (diag_c340) and the
 * limp-home (cam_err_lih); the engine revolution recognised from the cam
 * position against the crank (lv_crk_tooth_err bit 9, nr_pat_eng_rev);
 * and the fuel request output. Replaces cam_edge.a66. Diag_DTC_dd124,
 * Snapshot_Cam_Edge_Ctr and Calc_Crank_Tooth_Pattern are near (crk.c
 * calls them with CALLA); Set_Out_FuelReq is far (a far pointer table
 * names it). Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Diag_DTC_dd124(void) __asm__("DIAG_DTC_DD124");
void _near Snapshot_Cam_Edge_Ctr(void) __asm__("SNAPSHOT_CAM_EDGE_CTR");
void _near Calc_Crank_Tooth_Pattern(void) __asm__("CALC_CRANK_TOOTH_PATTERN");
void Set_Out_FuelReq(void) __asm__("SET_OUT_FUELREQ");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define result U8(dtc_test_result)
#define debounce U8(diag_c340)

/* pos within c +/- w (byte arithmetic, saturating) */
static int within(unsigned char pos, unsigned char c, unsigned char w)
{
    return pos >= (unsigned char)sub_r12_13_ret_r4(c, w) && pos <= (unsigned char)Sat_Add_U8(c, w);
}

/* an edge average from a position: 0 below the reference correction,
   else (x + 8000h) >> 4 rounded up from 10/16 */
static unsigned char edge_av(unsigned pos)
{
    int x = Sat_Sub_S16(pos, c_cam_ref_cor_ivvt_in_1 + 0x7FFFU);
    unsigned v = x + 0x8000U;

    if (x < 0)
        return 0;
    return (v >> 4) + ((v & 15) > 9);
}

static void dtc(void)
{
    DTC_Update_Immediate(0xD124, 0x52B2);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 6);
    if (U8(diag_d12e) & 0x20)
        ZS_U16(dtc_grp_maf_dif) &= 0xFFBF;
}

/* the edge at the right tooth for the level: the averages, or 8 */
static void check_edge(unsigned pm)
{
    unsigned char pos = cam_1_psn_av >> 4;
    unsigned char ref = *(unsigned char *)(*(unsigned *)(pm + 8) + 1);
    int own = cam_1_level != 0;
    unsigned char c = own ? c_cam_1_edge_tooth_pos : c_cam_1_edge_tooth_neg;
    unsigned char other = own ? c_cam_1_edge_tooth_neg : c_cam_1_edge_tooth_pos;

    if (cam_err_lih != 0) {
        /* in limp-home either tooth will do */
        if (!within(pos, c, c_cam_dyw_diag) && !within(pos, other, c_cam_dyw_diag))
            result = 8;
    } else if (!within(pos, c, c_cam_dyw_diag)) {
        result = 8;
    } else if (own) {
        cam_rise_av = edge_av(Sat_Add_U16_FFFF(ref, 0xA0 - (int)*(signed char *)(pm + 0x13)));
    } else {
        cam_fall_av = edge_av(Sat_Add_U16_FFFF(ref, 0x460));
    }
}

void _near Diag_DTC_dd124(void)
{
    unsigned pm = ZS_U16(p_ivvt_cam_m);
    unsigned ctr;

    if (pm == 0xCADA) {
        *(unsigned *)(pm + 0x08) = 0xF6D0;
        *(unsigned *)(pm + 0x10) = 0xF6D4;
        *(int *)(pm + 0x12) = cam_ad_ivvt_in_1;
    }
    if (!TST(can_fd58, 9) || !TST(sched_flags2, 14) || TST(lv_cam_err, 5) || TST(lv_crk_tooth_err, 7) ||
        TST(lv_crk_tooth_err, 9))
        return;
    ctr = cam_1_edge_ctr;
    if (ctr == ZS_U16(diag_cdc2) + 1)
        check_edge(pm);
    else
        result = 4;
    ZS_U16(diag_cdc2) = ctr;

    if (result == 0) {
        /* healing: in limp-home only at a steady speed above idle, a few
           engine stops at most */
        if (cam_err_lih != 0 &&
            (U8(diag_c346) != 0 || Sat_Add_U16_FFFF(c_n_cam_lih_diag, n_sp_is_max) >= n_C93C ||
             (int)Abs_S16_Simple(n_grd) >= c_n_grd_cam_lih_diag || U8(diag_c345) >= c_cam_diag_eng_stop_max))
            return;
        if (debounce == 0 || --debounce != 0)
            return;
        dtc();
        _putbit(1, lv_crk_tooth_err, 6);
        if (cam_err_lih != 0) {
            U8(diag_c345)++;
            U8(lv_sched_diag_inh) |= 0x10;
        }
        return;
    }
    if (debounce >= c_abc_max_cam) {
        result = 0;
    } else {
        debounce = Sat_Add_U8(debounce, c_abc_inc_cam);
        if (debounce < c_abc_max_cam) {
            result = 0;
        } else {
            debounce = c_abc_max_cam;
            dtc();
        }
    }
    if (!TST(lv_crk_tooth_err, 6) && TST(lv_cam_err, 6)) {
        _putbit(1, lv_crk_tooth_err, 6);
        cam_err_lih = 1;
        dbl_igc = 1;
    }
}

void _near Snapshot_Cam_Edge_Ctr(void)
{
    ZS_U16(diag_cdc2) = cam_1_edge_ctr;
}

/* 78H - (c -/+ c_cam_eng_rev): the window mirrored about the revolution */
static unsigned char mirror_lo(unsigned char c)
{
    return sub_r12_13_ret_r4(0x78, (unsigned char)Sat_Add_U8(c, c_cam_eng_rev));
}

static unsigned char mirror_hi(unsigned char c)
{
    return sub_r12_13_ret_r4(0x78, (unsigned char)sub_r12_13_ret_r4(c, c_cam_eng_rev));
}

/* the cam position now and at the last revolution in the two edges'
   mirrored windows, in either order: an engine revolution recognised */
void _near Calc_Crank_Tooth_Pattern(void)
{
    unsigned char pos = cam_1_psn_av >> 4;
    unsigned char last = U8(crank_tim_1);
    int rev =
        (pos <= mirror_hi(c_cam_1_edge_tooth_neg) && pos >= mirror_lo(c_cam_1_edge_tooth_neg) &&
         mirror_hi(c_cam_1_edge_tooth_pos) >= last && mirror_lo(c_cam_1_edge_tooth_pos) <= last) ||
        (pos <= mirror_hi(c_cam_1_edge_tooth_pos) && pos >= mirror_lo(c_cam_1_edge_tooth_pos) &&
         mirror_hi(c_cam_1_edge_tooth_neg) >= last && mirror_lo(c_cam_1_edge_tooth_neg) <= last);

    _putbit(rev, lv_crk_tooth_err, 9);
    nr_pat_eng_rev = rev ? 8 : 0;
    U8(crank_tim_1) = pos;
}

void Set_Out_FuelReq(void)
{
    U8(state_fuel_req) |= 1;
    if (U8(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
}
