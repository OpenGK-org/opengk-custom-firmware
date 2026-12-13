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
#include "asw/dtc/dtc.h"
#include "asw/mwss/mwss.h"
#include "bits.h"

void Calc_MWSS_Vdif(void) __asm__("CALC_MWSS_VDIF");

#define result ZS_U8(dtc_test_result)
#define grp    ZS_U16(dtc_ncpl_0_)

void Diag_DTC_MWSS(void)
{
    result = FLAG(lv_err_pres_mwss) ? 4 : 0;
    DTC_Update_Debounced_OBD(dtc_rec_mwss__addr, DTC_DESC(DTC_ID_0x08_MWSS), c_abc_inc_mwss, c_abc_max_mwss);
    PUTFLAG(TST(dtc_status_work, 6), lv_mwss_err);
    if (ZS_U8(dtc_done_mwss) & 0x20)
        grp &= 0xFEFF;
    if (FLAG(lv_mwss_err))
        result = 4;
    else if (!FLAG(lv_vs_err) && !(grp & 0x0080))
        result = 0;
    DTC_Update_Immediate(dtc_rec_vs__addr, DTC_DESC(DTC_ID_0x09_P0501_VS));
    _putbit(TST(dtc_status_work, 6), lv_cam_err, 9);
    if (ZS_U8(dtc_done_vs) & 0x20)
        grp &= 0xFDFF;
}

void Calc_MWSS_Vdif(void)
{
    Reset_MWSS_Diag();
    v_dif_max_mwss_diag = 0;
}

void NVM_Save_s642(void)
{
    nvm_write(0x642, 0xF37E, 1);
}

void Calc_MWSS_Vdif_2(void)
{
    v_dif_max_mwss_diag = TST(lv_ecu_stat, 2) ? 0 : NVM_U8(0x642);
}
