/*
 * Intake air temperature.
 *
 * Acq_TIA_Mes: tia_mes from the sensor's voltage, its range and gradient
 * diagnoses (the substitute value while the fault is set), the start
 * value, and the plausibility diagnosis against the coolant temperature
 * after a cold soak (the spread of tia since start against a minimum
 * while driving slowly). Near: vs_seq.c calls it, and reads nothing
 * afterwards (tools/callers.py). Replaces tia.a66; the coolant temperature
 * (Acq_TCO_Mes) that was here is in tco_mes.c now.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

#define ISA   lv_n_max_isa_err

/* the range DTC (P0110 family, record 0D15CH) with the result set before */
static void tia_dtc(void)
{
    DTC_Update_Debounced(dtc_rec_tia__addr, DTC_DESC(DTC_ID_0x0A_P0112_P0113_TIA), c_abc_inc_tia, c_abc_max_tia);
    PUTFLAG(TST(dtc_status_work, 6), lv_tia_err);
    if (ZS_U8(dtc_done_tia) & 0x20)
        ZS_U16(dtc_ncpl_0_) &= 0xFBFF;
}

static _Bool any_err(void)
{
    return FLAG(lv_tco_err) || FLAG(lv_tco_stuck_err) || FLAG(lv_tco_stuck_rng_err) ||
           FLAG(lv_tco_grd_err) || FLAG(lv_tco_plaus_err);
}

void _near Acq_TIA_Mes(void)
{
    unsigned char r;

    v_tia = (ZS_U16(adc_tia) & 0x3FF) >> 2;
    Get_IP_Byte_Y_Axis(CAL_AT(sst_utal_kf_tal), v_tia);
    tia_mes = Get_IP_Byte_2D_Table(CAL_AT(ip_tia__vtia));
    if (tia_mes > c_tia_max_diag) {
        if (FLAG(lv_cdn_vb_min_diag)) {
            ZS_U8(dtc_test_result) = 2;
            tia_dtc();
        }
    } else if (tia_mes < c_tia_min_diag) {
        if (TST(ISA, 4) && FLAG(lv_cdn_vb_min_diag)) {
            ZS_U8(dtc_test_result) = 1;
            tia_dtc();
        }
    } else {
        if (FLAG(lv_cdn_vb_min_diag))
            tia_dtc();
        if (FLAG(lv_tia_err)) {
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
    _putbit(ZS_U8(dtc_abc_tia) != 0, ISA, 15);
    /* the substitute value */
    if (FLAG(lv_tia_err)) {
        if (any_err() || tco >= c_tco_diag)
            tia = c_tia_sub_tol_diag;
        else
            tia = c_tia_sub_bol_diag;
    }
    if (FLAG(lv_st) && TST(lv_pl, 8))
        tia_st = tia;
    if (!FLAG(lv_igk) || !FLAG(lv_cdn_vb_min_diag))
        return;

    /* plausibility: the timers since the coolant passed its threshold and
       since driving */
    if (tco > c_tco_tia_plaus) {
        if (ZS_U16(t_tco_min_tia_plaus) == 0)
            ZS_U16(t_tco_min_tia_plaus) = 0;
        else
            ZS_U16(t_tco_min_tia_plaus)--;
    } else {
        ZS_U16(t_tco_min_tia_plaus) = c_t_tco_min_tia_plaus;
    }
    if (vs > c_vs_min_tia_plaus) {
        if (ZS_U8(t_vs_min_tia_plaus) == 0)
            ZS_U8(t_vs_min_tia_plaus) = 0;
        else
            ZS_U8(t_vs_min_tia_plaus)--;
    }
    if (Get_IP_Word_2D_Table_DWord_YByte((const struct ip2d *)ip2d_tia_t_is__near, tia_st) < t_is)
        _putbit(1, ISA, 10);
    if (!FLAG(lv_tia_err) && !FLAG(lv_vs_err) && !FLAG(lv_mwss_err) && !FLAG(lv_tco_err) &&
        !FLAG(lv_tco_plaus_err) && !FLAG(lv_tco_stuck_err) && !FLAG(lv_tco_stuck_rng_err) &&
        !FLAG(lv_tco_grd_err) && t_ast > c_t_tia_plaus && TST(ISA, 10) &&
        (int)tco - (int)tco_st > (int)c_tco_dif_tia_plaus - 0x40 && ZS_U16(t_tco_min_tia_plaus) == 0 &&
        ZS_U8(t_vs_min_tia_plaus) == 0)
        _putbit(1, ISA, 5);
    else
        _putbit(0, ISA, 5);
    if (tia < tia_min_tia_plaus_diag)
        tia_min_tia_plaus_diag = tia;
    else if (tia > tia_max_tia_plaus_diag)
        tia_max_tia_plaus_diag = tia;

    if (!TST(ISA, 5) || vs >= c_vs_tia_plaus) {
        ZS_U8(t_vs_tia_plaus) = c_t_vs_tia_plaus;
        return;
    }
    if (ZS_U8(t_vs_tia_plaus) > 1) {
        ZS_U8(t_vs_tia_plaus)--;
        return;
    }
    ZS_U8(t_vs_tia_plaus) = 0;
    r = 0;
    if ((unsigned char)Abs_Dif_Wrap(tia, tia_st) < c_tia_plaus_diag) {
        unsigned char spread = Abs_Dif_Wrap(tia_max_tia_plaus_diag,
                                                                      tia_min_tia_plaus_diag);

        if (spread < Get_IP_Byte_2D_Table_DWord_YByte((const struct ip2d *)ip2d_tia_spread_max__near, tia_st))
            r = 8;
    }
    ZS_U8(dtc_test_result) = r;
    DTC_Update_Debounced(dtc_rec_tia_plaus_diag__addr, DTC_DESC(DTC_ID_0x0B_P0111_TIA_PLAUS_DIAG), c_abc_inc_tia_plaus_diag, c_abc_max_tia_plaus_diag);
    PUTFLAG(TST(dtc_status_work, 6), lv_tia_plaus_err);
    if (ZS_U8(dtc_done_tia_plaus_diag) & 0x20)
        ZS_U16(dtc_ncpl_0_) &= 0xF7FF;
    if (!TST(ISA, 11) && ((unsigned char)Div_Ratio_U8_Sat(c_abc_max_tia_plaus_diag, c_abc_inc_tia_plaus_diag) >> 1))
        _putbit(1, ISA, 11);
}

/* the coolant range DTC (record 0D178H) */
