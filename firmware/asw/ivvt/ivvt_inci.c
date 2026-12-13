/*
 * IVVT diagnosis DTCs: mechanical reference adaptation (record 0D5F4H),
 * tooth offset (0D602H), cam difference (0D61EH). Replaces ivvt_inci.a66.
 * The three setters take a result byte (0: no test, bit 0: failed) and
 * return the DTC's status in USR0 (_Bool), which ivvt_meas.c (was ivvt_elec.a66) reads after
 * the call. Callers read no registers otherwise (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/ivvt/ivvt.h"
#include "bits.h"

#define trip lv_diag_trip_avl_ivvt
#define result ZS_U8(dtc_test_result)
#define ncpl_5 ZS_U16(dtc_ncpl_5_)
#define ncpl_6 ZS_U16(dtc_ncpl_6_)

/* each DTC's status bit and its group bit, cleared when the done byte has
   bit 5 (macros: _putbit's bit number is a constant) */
#define DONE_AD_MEC_REF() do { \
        _putbit(TST(dtc_status_work, 6), lv_can_bus_off_err, 14); \
        if (ZS_U8(dtc_done_ad_mec_ref_ivvt) & 0x20) ncpl_5 &= 0xBFFF; } while (0)
#define DONE_TOOTH_OFF() do { \
        _putbit(TST(dtc_status_work, 6), lv_can_bus_off_err, 15); \
        if (ZS_U8(dtc_done_tooth_off_ivvt) & 0x20) ncpl_5 &= 0x7FFF; } while (0)
#define DONE_CAM_DIF() do { \
        _putbit(TST(dtc_status_work, 6), lv_acp_err, 1); \
        if (ZS_U8(dtc_done_cam_dif_ivvt) & 0x20) ncpl_6 &= 0xFFFD; } while (0)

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
    ZS_U8(dtc_abc_ad_mec_ref_ivvt) = 1;
    DTC_Update_Debounced(dtc_rec_ad_mec_ref_ivvt__addr, DTC_DESC(DTC_ID_0x5E_AD_MEC_REF_IVVT), c_abc_inc_ad_mec_ref_ivvt, c_abc_max_ad_mec_ref_ivvt);
    DONE_AD_MEC_REF();
    ZS_U8(dtc_abc_tooth_off_ivvt) = 1;
    DTC_Update_Debounced(dtc_rec_tooth_off_ivvt__addr, DTC_DESC(DTC_ID_0x5F_TOOTH_OFF_IVVT), c_abc_inc_tooth_off_ivvt, c_abc_max_tooth_off_ivvt);
    DONE_TOOTH_OFF();
    DTC_Update_Immediate(dtc_rec_cam_dif_ivvt__addr, DTC_DESC(DTC_ID_0x61_P0011_CAM_DIF_IVVT));
    DONE_CAM_DIF();
    ZS_U8(lv_ivvt_cbc4) = 0;
    ZS_U16(lv_ivvt_cbc6) = 0;
}

_Bool Diag_DTC_AD_Mec_Ref_IVVT(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced_OBD(dtc_rec_ad_mec_ref_ivvt__addr, DTC_DESC(DTC_ID_0x5E_AD_MEC_REF_IVVT), c_abc_inc_ad_mec_ref_ivvt, c_abc_max_ad_mec_ref_ivvt);
        DONE_AD_MEC_REF();
    }
    return TST(lv_can_bus_off_err, 14);
}

_Bool Diag_DTC_Tooth_Off_IVVT(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced_OBD(dtc_rec_tooth_off_ivvt__addr, DTC_DESC(DTC_ID_0x5F_TOOTH_OFF_IVVT), c_abc_inc_tooth_off_ivvt, c_abc_max_tooth_off_ivvt);
        DONE_TOOTH_OFF();
    }
    return TST(lv_can_bus_off_err, 15);
}

_Bool Diag_DTC_Cam_Dif_IVVT(unsigned r)
{
    if ((unsigned char)r != 0) {
        result = (r & 1) ? 8 : 0;
        DTC_Update_Debounced(dtc_rec_cam_dif_ivvt__addr, DTC_DESC(DTC_ID_0x61_P0011_CAM_DIF_IVVT), c_abc_inc_cam_dif_ivvt, c_abc_max_cam_dif_ivvt);
        DONE_CAM_DIF();
    }
    return TST(lv_acp_err, 1);
}
