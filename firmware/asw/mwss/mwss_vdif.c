/*
 * MWSS voltage-difference diagnosis: its two DTCs (status records 0D140H
 * debounced, 0D14EH immediate) and the maximum difference kept in the NVM
 * block at 642H. Replaces mwss_vdif.a66. Calc_MWSS_Vdif is a
 * pointer-table target; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Diag_DTC_dd140(void) __asm__("DIAG_DTC_DD140");
void Calc_MWSS_Vdif(void) __asm__("CALC_MWSS_VDIF");
void NVM_Save_s642(void) __asm__("NVM_SAVE_S642");
void Calc_MWSS_Vdif_2(void) __asm__("CALC_MWSS_VDIF_2");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Reset_Df380_408(void) __asm__("RESET_DF380_408");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define result ZS_U8(dtc_test_result)
#define grp    ZS_U16(dtc_grp_maf_dif)

void Diag_DTC_dd140(void)
{
    result = TST(lv_err_pres_mwss, 3) ? 4 : 0;
    DTC_Update_Debounced_OBD(0xD140, 0x52DE, c_abc_inc_mwss, c_abc_max_mwss);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 8);
    if (ZS_U8(diag_d14a) & 0x20)
        grp &= 0xFEFF;
    if (TST(lv_cam_err, 8))
        result = 4;
    else if (!TST(lv_cam_err, 7) && !(grp & 0x0080))
        result = 0;
    DTC_Update_Immediate(0xD14E, 0x52F4);
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 9);
    if (ZS_U8(diag_d158) & 0x20)
        grp &= 0xFDFF;
}

void Calc_MWSS_Vdif(void)
{
    Reset_Df380_408();
    v_dif_max_mwss_diag = 0;
}

void NVM_Save_s642(void)
{
    nvm_write(0x642, 0xF37E, 1);
}

void Calc_MWSS_Vdif_2(void)
{
    v_dif_max_mwss_diag = TST(can_fd58, 2) ? 0 : NVM_U8(0x642);
}
