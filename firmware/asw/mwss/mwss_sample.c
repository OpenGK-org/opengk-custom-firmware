/*
 * MWSS (manifold pressure) sensor plausibility: minimum, maximum and
 * difference of its voltage over c_nr_mwss_sample samples, against the
 * thresholds moving and standing; the DTC through Diag_DTC_dd140, and a
 * healing delay diag_f6d8 while it's reported. Replaces mwss_sample.a66.
 * Diag_MWSS is a pointer-table target; callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_MWSS(void) __asm__("DIAG_MWSS");
void Reset_Df380_408(void) __asm__("RESET_DF380_408");
void Diag_DTC_dd140(void) __asm__("DIAG_DTC_DD140");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define v_now ZS_U8(diag_f380)
#define t_heal ZS_U16(diag_f6d8)

static unsigned char sample(void)
{
    return (unsigned char)((ZS_U16(diag_fa82) & 0x03FF) >> 2);
}

void Diag_MWSS(void)
{
    unsigned char x = sample(), d;

    v_now = x;
    if (!TST(can_fd58, 11))
        return;
    if (x > v_max_mwss_diag)
        v_max_mwss_diag = x;
    else if (v_now < v_min_mwss_diag)
        v_min_mwss_diag = v_now;
    d = (unsigned char)sub_r12_13_ret_r4(v_max_mwss_diag, v_min_mwss_diag);
    v_dif_mwss_diag = d;
    if (d > v_dif_max_mwss_diag)
        v_dif_max_mwss_diag = d;

    if (nr_mwss_diag_sample != 0) {
        nr_mwss_diag_sample--;
    } else {
        if ((vs != 0 && v_dif_mwss_diag > c_v_thd_mwss) ||
            (vs == 0 && (v_min_mwss_diag < c_v_thd_min_mwss || v_max_mwss_diag > c_v_thd_max_mwss))) {
            _putbit(1, lv_err_pres_mwss, 3);
            Diag_DTC_dd140();
        } else {
            _putbit(0, lv_err_pres_mwss, 3);
            if (!TST(lv_cam_err, 8))
                Diag_DTC_dd140();
        }
        nr_mwss_diag_sample = c_nr_mwss_sample;
        v_max_mwss_diag = v_now;
        v_min_mwss_diag = v_now;
        v_dif_mwss_diag = 0;
    }

    if (TST(lv_err_pres_mwss, 3)) {
        t_heal = c_t_mwss_min_cnl;
    } else if (TST(lv_cam_err, 8) && vs > c_vs_min_mwss_cnl) {
        if (t_heal != 0) {
            t_heal--;
        } else {
            t_heal = c_t_mwss_min_cnl;
            Diag_DTC_dd140();
        }
    }
}

void Reset_Df380_408(void)
{
    unsigned char x = sample();

    v_now = x;
    v_max_mwss_diag = x;
    v_min_mwss_diag = v_now;
    v_dif_mwss_diag = 0;
    _putbit(0, lv_err_pres_mwss, 3);
    nr_mwss_diag_sample = c_nr_mwss_sample;
    t_heal = c_t_mwss_min_cnl;
}
