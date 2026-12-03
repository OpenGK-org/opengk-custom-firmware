/*
 * Knock sensor diagnosis: the enable conditions (lv_knks_1_err_dyw bit
 * 14), the dynamic value per sensor k (the knock signal's distance from
 * its reference, >> 6) with its integral over c_cycnr_knks_diag
 * cylinders and the error counters, the noise-level range check (bit 4)
 * and the DTC (record 0D3E0H). Replaces knks.a66. The per-sensor values
 * sit at addresses that overlap between sensors (0CC1CH + 2k, 0CC1EH + 2k;
 * 0C31CH + k, 0C31DH + k), indexed as the assembly did. A variable shift
 * on the C166 uses the count's low 4 bits (SHL Rw, Rw): kept as & 15.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_Knks_Cond(void) __asm__("DIAG_KNKS_COND");
void Diag_Knks_Dyw(unsigned char k) __asm__("DIAG_KNKS_DYW");
void Set_Knks_Err_Dyw(void) __asm__("SET_KNKS_ERR_DYW");
void Diag_Knks_SetDTC(void) __asm__("DIAG_KNKS_SETDTC");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err lv_knks_1_err_dyw
#define W(a) (*(unsigned *)(a))
#define B(a) (*(unsigned char *)(a))
#define DYW(k) W(0xCC1CU + 2U * (k))     /* the dynamic value */
#define INT(k) W(0xCC1EU + 2U * (k))     /* its integral */
#define CYC(k) B(0xC31CU + (k))          /* cylinders integrated */
#define BAD(k) B(0xC31DU + (k))          /* error debounce */
#define BIT(n) (1U << ((n) & 15U))

void Diag_Knks_Cond(void)
{
    if (!TST(lv_cam_ad_avl_nvmy_ivvt, 5) || maf_word <= c_maf_min_knks_diag || n_32 <= c_n_min_knks_diag ||
        TST(lv_pl, 2) || TST(lv_pl, 1)) {
        _putbit(0, err, 14);
        _putbit(1, err, 11);
    } else if (ZS_U8(crank_tim_6) != 0 || cam_err_lih != 0 || ZS_U8(lv_knk_c2fa) != 0) {
        _putbit(0, err, 14);
        _putbit(1, err, 11);
        ZS_U16(g_f876) &= 0xFEFF;
    } else {
        _putbit(1, err, 14);
    }
    if (TST(err, 14)) {
        if (BIT(cyl_id_knk) & 0x0A)
            Diag_Knks_Dyw(0);
        Set_Knks_Err_Dyw();
        Diag_Knks_SetDTC();
    }
}

void Diag_Knks_Dyw(unsigned char k)
{
    unsigned c2 = 2U * cyl_id_knk;

    DYW(k) = Abs_Diff_U16(W(0xCBF2U + c2), W(0xFBB4U + c2)) >> 6;
    if (TST(err, 11)) {
        /* restarting: the integral and counters from zero */
        CYC(k) = 0;
        INT(k) = 0;
        _putbit(0, err, 11);
        if (!TST(lv_dur_igc_0_err, 8))
            BAD(k) = 0;
        return;
    }
    INT(k) += DYW(k);
    CYC(k)++;
    if (INT(k) >= c_v_int_knks_diag) {
        if (CYC(k) < c_cycnr_knks_diag)
            _putbit(0, err, 6);
        CYC(k) = 0;
        INT(k) = 0;
    } else if (CYC(k) >= c_cycnr_knks_diag) {
        _putbit(1, err, 6);
        CYC(k) = 0;
        INT(k) = 0;
    }

    if (DYW(k) > c_dyw_min_knks_diag || (BIT(k) & err)) {
        if (BAD(k) > 5 && TST(lv_dur_igc_0_err, 8)) {
            BAD(k) -= 5;
        } else {
            BAD(k) = 0;
            _putbit(0, err, 2);
        }
    } else if (BAD(k) >= c_cycnr_knks_diag) {
        if (k != 0) {
            if (TST(err, 7))
                _putbit(1, err, 3);
        } else if (TST(err, 6)) {
            _putbit(1, err, 2);
        }
    } else {
        BAD(k)++;
    }
    if (DYW(k) > c_dyw_min_knks_diag)
        err |= BIT(k);
    else
        err &= ~BIT(k);
}

void Set_Knks_Err_Dyw(void)
{
    unsigned char nl = B(0xCBF3U + 2U * cyl_id_knk);

    if (nl < c_nl_min_diag || nl > c_nl_max_diag)
        _putbit(1, err, 4);
}

void Diag_Knks_SetDTC(void)
{
    if (cyl_id_knk != 0)
        return;
    if (TST(err, 4) || TST(err, 2))
        ZS_U8(dtc_test_result) = 8;
    DTC_Update_Debounced(0xD3E0, 0x56FE, c_abc_inc_nl_knk, c_abc_max_nl_knk);
    _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 8);
    if (ZS_U8(lv_knk_d3ea) & 0x20)
        ZS_U16(dtc_st_grp_igc) &= 0xFEFF;
    _putbit(0, err, 4);
}
