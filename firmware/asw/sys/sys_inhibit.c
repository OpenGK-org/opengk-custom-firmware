/*
 * The catalyst and lambda diagnoses' inhibits (lv_cat_diag_inh_1,
 * lv_inh_int_puc_1): all set when the variant has no catalyst diagnosis,
 * else each from the faults that disable it (cam, crank, ignition, lambda
 * limits, the O2 monitors' done flags, the coding); the rate-based
 * monitors' counters restored from the NVM block at 5DCH (19 pairs at
 * 5DCH/602H, the cycle counters at 628H/62AH, the sum of 50H bytes at
 * 62CH) through the pointer table at 46C0H, or cleared; and the
 * drive-cycle inhibit (lv_cat_diag_inh_1 bit 14).
 *
 * Calc_Cat_Diag_Inhibit_2 is the TASKING compiler's bit code: it builds
 * each result in lv_cat_diag_inh_1 bits 12/13 and USR0 (BMOV, BCMP's OR
 * in PSW.V) and moves it on. The same writes in the same order here, so
 * those scratch bits end as they did. All far; callers read nothing
 * afterwards (tools/callers.py). Replaces sys_inhibit.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "nvm.h"

void Calc_Cat_Diag_Inhibit(void) __asm__("CALC_CAT_DIAG_INHIBIT");
void Calc_Cat_Diag_Inhibit_2(void) __asm__("CALC_CAT_DIAG_INHIBIT_2");
void NVM_Restore_s5dc(void) __asm__("NVM_RESTORE_S5DC");
void Set_Cat_Diag_Inh(void) __asm__("SET_CAT_DIAG_INH");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ANY(w, m) (((w) & (m)) != 0)
#define B(n) (1U << (n))
#define INH lv_cat_diag_inh_1
#define PUC lv_inh_int_puc_1
#define CAM lv_cam_err
#define CPS lv_cps_err
#define LAM lv_lam_lim_1_err
#define IGC lv_dur_igc_0_err
#define ERC lv_er_carb_b4
#define FD58 can_fd58
#define CAT_EFF (ZS_U8(conf_cat_eff) == 1)
#define DONE(x) ((ZS_U8(x) & 0x10) != 0)
#define RBM_FLAGS ((unsigned char *)0xC370U)              /* 19 bytes */
#define RBM_PTR(i) (*(unsigned *const *)(0x46C0U + 4U * (i))) /* page 28H, DPP1 */

void Calc_Cat_Diag_Inhibit(void)
{
    if (ZS_U8(conf_lam) == 0)
        return;
    PUC |= B(12) | B(13) | B(11) | B(10) | B(9) | B(7) | B(2) | B(1);
    INH |= B(9) | B(8);
    if (!CAT_EFF)
        return;
    INH &= ~(B(7) | B(5) | B(4));
    INH |= B(0) | B(10) | B(11) | B(6) | B(1) | B(3) | B(2);
    PUC |= B(15) | B(14) | B(8) | B(3) | B(4);
}

/* bit 13 := !can_fd58.9, then PSW.V := bit 13 | !can_fd58.11 */
static _Bool not_both(void)
{
    _putbit(!TST(FD58, 9), INH, 13);
    return TST(INH, 13) || !TST(FD58, 11);
}

/* bit 13 := not_both | crank 5/6, then USR0 := bit 13 | ignition 0-3 */
static _Bool usr0_cps_igc(void)
{
    _Bool v = not_both() || ANY(CPS, B(5) | B(6));

    _putbit(v, INH, 13);
    return TST(INH, 13) || ANY(IGC, 0x000F);
}

void Calc_Cat_Diag_Inhibit_2(void)
{
    _Bool c;

    if (ZS_U8(conf_lam) == 0)
        return;

    c = ANY(IGC, 0x000F) || (!TST(lv_conf_mis, 4) && ANY(IGC, 0x00F0)) || TST(ERC, 4);
    _putbit(c, INH, 12);
    _putbit(c || TST(LAM, 3) || DONE(dtc_done_o2h_0), PUC, 1);

    c = ANY(CAM, B(6) | B(12) | B(13) | B(14) | B(10) | B(11) | B(0) | B(1) | B(2) | B(3)) ||
        ANY(CPS, B(5) | B(6)) || ANY(IGC, B(13) | B(14)) || ANY(LAM, B(0) | B(1));
    _putbit(c, INH, 12);
    _putbit(c || ANY(LAM, B(7) | B(5) | B(6) | B(13)) || ANY(CPS, B(1) | B(0)), PUC, 2);

    _putbit(0, PUC, 0);
    if (CAT_EFF) {
        _putbit(0, INH, 12);
        _putbit(0, PUC, 3);
    }
    if (CAT_EFF) {
        c = ANY(CPS, B(5) | B(6)) || ANY(CAM, B(2) | B(3) | B(0) | B(1) | B(5) | B(6) | B(12) | B(13) | B(14)) ||
            ANY(LAM, B(0) | B(1)) || TST(ERC, 5);
        _putbit(c, INH, 12);
        _putbit(c || ANY(LAM, B(7) | B(12) | B(5) | B(6) | B(8) | B(9)) || DONE(dtc_done_o2_0) ||
                ANY(CPS, B(0) | B(2) | B(3)) || ANY(LAM, B(13) | B(14)), PUC, 4);
    }
    if (ZS_U8(conf_cp) != 0) {
        c = ANY(CPS, B(5) | B(14) | B(15)) || ANY(IGC, 0x000F) || TST(lv_cp_set_close, 7);
        _putbit(c, INH, 12);
        _putbit(c || TST(LAM, 7), PUC, 5);
        c = ANY(CAM, B(10) | B(11) | B(12) | B(13) | B(14) | B(2) | B(3) | B(0)) || ANY(LAM, B(0) | B(1)) ||
            ANY(IGC, B(13) | B(14) | 0x00F0) || TST(ERC, 4);
        _putbit(c, INH, 12);
        _putbit(c || TST(CPS, 4) || ANY(LAM, B(3) | B(5) | B(6) | B(11) | B(13)), PUC, 6);
    }
    _putbit(0, INH, 12);
    _putbit(0, PUC, 7);
    if (CAT_EFF) {
        _putbit(0, INH, 12);
        _putbit(0, PUC, 8);
    }

    _putbit(not_both(), INH, 12);
    _putbit(TST(INH, 12), PUC, 9);
    _putbit(not_both(), INH, 12);
    _putbit(TST(INH, 12) || TST(LAM, 13), PUC, 10);
    _putbit(not_both(), INH, 12);
    _putbit(TST(INH, 12) || TST(LAM, 7) || TST(LAM, 13), PUC, 11);
    _putbit(usr0_cps_igc(), INH, 12);
    _putbit(TST(INH, 12) || TST(LAM, 13), PUC, 12);
    _putbit(not_both(), INH, 12);
    _putbit(TST(INH, 12) || ANY(LAM, B(5) | B(7) | B(13)) || ANY(CPS, B(0) | B(1)), PUC, 13);
    if (CAT_EFF) {
        _putbit(not_both(), INH, 12);
        _putbit(TST(INH, 12) || TST(LAM, 14), PUC, 14);
    }
    c = not_both() || ANY(CPS, B(5) | B(6)) ||
        ANY(CAM, B(2) | B(3) | B(10) | B(12) | B(13) | B(14) | B(0) | B(1) | B(5) | B(6)) ||
        ANY(LAM, B(0) | B(1)) || TST(ERC, 5);
    _putbit(c, INH, 12);
    _putbit(TST(INH, 12) || TST(LAM, 7) || ANY(CPS, B(4) | B(1) | B(0)) || ANY(LAM, B(5) | B(6) | B(13)),
            PUC, 15);
    if (CAT_EFF) {
        _putbit(usr0_cps_igc(), INH, 12);
        _putbit(TST(INH, 12) || TST(LAM, 14), INH, 0);
    }

    if (CAT_EFF) {
        c = !TST(FD58, 12) ||
            ANY(CAM, B(12) | B(13) | B(14) | B(10) | B(11) | B(0) | B(1) | B(2) | B(3) | B(6)) ||
            ANY(LAM, B(0) | B(1)) || ANY(CPS, B(5) | B(6)) || TST(ERC, 5);
        _putbit(c, INH, 12);
        _putbit(c || TST(LAM, 7) || ANY(CPS, B(1) | B(0)) || TST(LAM, 13), INH, 1);
    }
    if (CAT_EFF) {
        c = ANY(CAM, B(6) | B(5) | B(12) | B(13) | B(14) | B(0) | B(1) | B(2) | B(3) | B(7) | B(8)) ||
            ANY(LAM, B(0) | B(1)) || ANY(CPS, B(5) | B(6)) || TST(ERC, 5) || TST(lv_acp_err, 1) ||
            ANY(lv_can_bus_off_err, B(14) | B(15)) || ANY(lv_diag_trip_avl_ivvt, B(5) | B(3) | B(4));
        _putbit(c, INH, 12);
        _putbit(c || ANY(LAM, B(7) | B(5) | B(6) | B(8) | B(9) | B(12) | B(14) | B(13)) ||
                ANY(CPS, B(3) | B(2) | B(4)) || DONE(dtc_done_o2_0) || DONE(g_d29a), INH, 3);
    }
    if (CAT_EFF && TST(lv_pl, 9))
        _putbit(!TST(FD58, 12) || TST(INH, 3), INH, 2);

    c = ANY(CAM, B(6) | B(5) | B(12) | B(13) | B(14) | B(0) | B(1) | B(2) | B(3) | B(7) | B(8)) ||
        ANY(LAM, B(0) | B(1)) || ANY(CPS, B(5) | B(6)) || TST(ERC, 5);
    _putbit(c, INH, 12);
    _putbit(c || ANY(LAM, B(7) | B(5) | B(6) | B(13)) || TST(CPS, 4), INH, 5);
    _putbit(!TST(lv_cdn_diag_maf_dif_ch_int, 11) && TST(FD58, 12) && !TST(INH, 5), INH, 4);

    if (CAT_EFF) {
        c = ANY(CAM, B(5) | B(6) | B(2) | B(3) | B(7) | B(0) | B(1) | B(12) | B(13) | B(14) | B(8)) ||
            ANY(CPS, B(5) | B(6)) || ANY(LAM, B(0) | B(1)) || ANY(IGC, 0x000F) || ANY(ERC, B(4) | B(5));
        _putbit(c, INH, 12);
        _putbit(c || ANY(LAM, B(7) | B(3) | B(5) | B(6) | B(8) | B(9) | B(11) | B(13) | B(12) | B(14)) ||
                DONE(dtc_done_o2_2) || DONE(dtc_done_o2_1) || ANY(CPS, B(4) | B(1) | B(0)), INH, 7);
        _putbit(TST(lv_cdn_diag_maf_dif_ch_int, 11) || !TST(FD58, 12) || TST(INH, 7), INH, 6);
    }

    _putbit(ANY(LAM, B(3) | B(11)), INH, 8);
    _putbit(!(TST(FD58, 9) && TST(FD58, 12)), INH, 12);
    _putbit(TST(INH, 12), INH, 9);
    if (CAT_EFF) {
        _putbit(ANY(LAM, B(8) | B(12)), INH, 10);
        _putbit(!(TST(FD58, 9) && TST(FD58, 12)), INH, 12);
        _putbit(TST(INH, 12), INH, 11);
    }
}

void NVM_Restore_s5dc(void)
{
    unsigned i;

    _putbit(0, INH, 14);
    for (i = 0; i < 0x13; i++)
        RBM_FLAGS[i] = 0;
    if (TST(FD58, 2) || NVM_U16(0x62C) != nvm_sum(0x5DC, 0x50)) {
        for (i = 0; i < 0x13; i++) {
            unsigned *p = RBM_PTR(i);

            p[0] = 0;
            p[1] = 0;
        }
        ZS_U16(ctr_igk_cyc_rbm) = 0;
        ZS_U16(ctr_cdn_obd_rbm) = 0;
        return;
    }
    for (i = 0; i < 0x13; i++) {
        unsigned *p = RBM_PTR(i);

        p[0] = NVM_U16(0x5DC + 2 * i);
        p[1] = NVM_U16(0x602 + 2 * i);
    }
    ZS_U16(ctr_igk_cyc_rbm) = NVM_U16(0x628);
    ZS_U16(ctr_cdn_obd_rbm) = NVM_U16(0x62A);
}

void Set_Cat_Diag_Inh(void)
{
    unsigned i;

    for (i = 0; i < 0x13; i++)
        RBM_FLAGS[i] = 0;
    _putbit(ANY(CAM, B(7) | B(8) | B(10) | B(11) | B(2) | B(0)) || TST(lv_amp_ad_rst, 15) ||
            TST(lv_err_maf_tps_ratio_2, 0) || lc_inh_dc_rbm != 0, INH, 14);
}
