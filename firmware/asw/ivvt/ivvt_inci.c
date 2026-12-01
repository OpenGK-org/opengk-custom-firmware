/*
 * IVVT diagnosis DTCs: mechanical reference adaptation (record 0D5F4H),
 * tooth offset (0D602H), cam difference (0D61EH). Replaces ivvt_inci.a66.
 * The three setters take a result byte (0: no test, bit 0: failed) and
 * return the DTC's status in USR0 (_Bool), which ivvt_elec.a66 reads after
 * the call. Callers read no registers otherwise (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_IVVT_CamDif_Inci(void) __asm__("DIAG_IVVT_CAMDIF_INCI");
_Bool Diag_DTC_dd5f4(unsigned r) __asm__("DIAG_DTC_DD5F4");
_Bool Diag_IVVT_SetDTC_d602(unsigned r) __asm__("DIAG_IVVT_SETDTC_D602");
_Bool Diag_IVVT_SetDTC_d61e(unsigned r) __asm__("DIAG_IVVT_SETDTC_D61E");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define trip lv_diag_trip_avl_ivvt
#define result ZS_U8(dtc_test_result)
#define grp_can ZS_U16(dtc_st_grp_can)
#define grp_acp ZS_U16(diag_f86e)

/* each DTC's status bit and its group bit, cleared when the done byte has
   bit 5 (macros: _putbit's bit number is a constant) */
#define AFTER_D5F4() do { \
        _putbit(TST(dtc_status_work, 6), lv_can_bus_off_err, 14); \
        if (ZS_U8(g_d5fe) & 0x20) grp_can &= 0xBFFF; } while (0)
#define AFTER_D602() do { \
        _putbit(TST(dtc_status_work, 6), lv_can_bus_off_err, 15); \
        if (ZS_U8(lv_ivvt_d60c) & 0x20) grp_can &= 0x7FFF; } while (0)
#define AFTER_D61E() do { \
        _putbit(TST(dtc_status_work, 6), lv_acp_err, 1); \
        if (ZS_U8(lv_ivvt_d628) & 0x20) grp_acp &= 0xFFFD; } while (0)

void Diag_IVVT_CamDif_Inci(void)
{
    _putbit(1, trip, 6);
    _putbit(0, trip, 7);
    _putbit(0, trip, 8);
    _putbit(0, trip, 12);
    _putbit(0, trip, 11);
    ctr_cam_sp_chg = 0;
    ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_rbm_cam_dif_ivvt = 0;
    ivvt_in_1_struct_diag_mec_inci_ivvt_lv_inh_diag_cam_dif_ivvt = 1;
    ZS_U8(lv_ivvt_d5f5) = 1;
    DTC_Update_Debounced(0xD5F4, 0x5A42, c_abc_inc_ad_mec_ref_ivvt, c_abc_max_ad_mec_ref_ivvt);
    AFTER_D5F4();
    ZS_U8(lv_ivvt_d603) = 1;
    DTC_Update_Debounced(0xD602, 0x5A58, c_abc_inc_tooth_off_ivvt, c_abc_max_tooth_off_ivvt);
    AFTER_D602();
    DTC_Update_Immediate(0xD61E, 0x5A84);
    AFTER_D61E();
    ZS_U8(lv_ivvt_cbc4) = 0;
    ZS_U16(lv_ivvt_cbc6) = 0;
}

_Bool Diag_DTC_dd5f4(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced_OBD(0xD5F4, 0x5A42, c_abc_inc_ad_mec_ref_ivvt, c_abc_max_ad_mec_ref_ivvt);
        AFTER_D5F4();
    }
    return TST(lv_can_bus_off_err, 14);
}

_Bool Diag_IVVT_SetDTC_d602(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced_OBD(0xD602, 0x5A58, c_abc_inc_tooth_off_ivvt, c_abc_max_tooth_off_ivvt);
        AFTER_D602();
    }
    return TST(lv_can_bus_off_err, 15);
}

_Bool Diag_IVVT_SetDTC_d61e(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced(0xD61E, 0x5A84, c_abc_inc_cam_dif_ivvt, c_abc_max_cam_dif_ivvt);
        AFTER_D61E();
    }
    return TST(lv_acp_err, 1);
}
