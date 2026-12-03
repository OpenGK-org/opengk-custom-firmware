/*
 * IVVT: the oil-control valve's electrical DTC (0D610H) from the two
 * checks behind it, the valve's driver (Diag_IVVT_SetDTC_d602, +0E7H in
 * the cam record) and the cam's mechanical position check
 * (Diag_DTC_dd5f4, +0E2H: off its reference in states 1 and 4, outside
 * its target band in state 2), with the battery voltage high enough.
 * Passed once neither check nor the CAN group bits flag it.
 *
 * Split from ivvt_elec.a66, which keeps IVVT_CamMeas_Dispatch (a `JMPI`
 * dispatcher into ivvt_meas.a66's arms). Diag_DTC_dd610's parameter (R12)
 * is a record of two pointers to the cam position bytes; state_ivvt is
 * read as a word, as the assembly does. Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_cam_dif_int_save_ivvt_in_1_07e(void) __asm__("SET_CAM_DIF_INT_SAVE_IVVT_IN_1_07E");
void Diag_IVVT_Elec_SetDTC(void) __asm__("DIAG_IVVT_ELEC_SETDTC");
void Diag_DTC_dd610(const unsigned *rec) __asm__("DIAG_DTC_DD610");
_Bool Diag_DTC_dd5f4(unsigned r) __asm__("DIAG_DTC_DD5F4");
_Bool Diag_IVVT_SetDTC_d602(unsigned r) __asm__("DIAG_IVVT_SETDTC_D602");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(k) (*(unsigned char *)(m + (k)))
#define ST   ZS_U16(state_ivvt)

static void dtc(unsigned char res)
{
    ZS_U8(dtc_test_result) = res;
    DTC_Update_Immediate(0xD610, 0x5A6E);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 0);
    if (ZS_U8(g_d61a) & 0x20)
        ZS_U16(diag_f86e) &= 0xFFFE;
}

/* the battery high enough and the valve's diagnosis not inhibited */
static _Bool enabled(void)
{
    return vb >= c_vb_diag_ivvt && !TST(lv_diag_trip_avl_ivvt, 1) && !TST(lv_cam_ad_di_ivvt, 4);
}

void Set_cam_dif_int_save_ivvt_in_1_07e(void)
{
    cam_dif_int_save_ivvt_in_1 = 0;
}

void Diag_IVVT_Elec_SetDTC(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    if (enabled() && B(0x21) != 0) {
        /* the commanded and the read-back output state */
        unsigned char r = **(unsigned **)(m + 0x0A) == **(unsigned **)(m + 0x08) ? 0x10 : 0x11;

        B(0xE7) = Diag_IVVT_SetDTC_d602(r);
    }
    if (B(0xE7) != 0)
        dtc(8);
}

void Diag_DTC_dd610(const unsigned *rec)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);
    const unsigned char *tgt = (const unsigned char *)rec[0];
    unsigned char r = 0;

    if (enabled()) {
        r = 0x10;
        if ((ST == 1 || ST == 4) &&
            (unsigned char)subtract_r12_r13_negate_if_not_rets_r4(B(0x17), *tgt) > c_cam_hys_ref_ivvt) {
            r = 0x11;
        } else if (ST == 2) {
            unsigned char lo = Max0_S16((int)*tgt - (int)*(const unsigned char *)rec[1] -
                                        (int)c_cam_hys_diag_mec_ivvt);

            if (B(0x14) < lo || B(0x14) > (unsigned char)Sat_Add_U8(*tgt, c_cam_hys_diag_mec_ivvt))
                r = 0x11;
        }
    }
    B(0xE2) = Diag_DTC_dd5f4(r);
    if (B(0xE2) != 0)
        dtc(8);
    if (!(ZS_U16(dtc_st_grp_can) & 0x4000) && B(0xE2) == 0 && !(ZS_U16(dtc_st_grp_can) & 0x8000) &&
        B(0xE7) == 0)
        dtc(0);
}
