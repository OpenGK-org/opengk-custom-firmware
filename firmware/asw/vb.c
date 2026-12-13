/*
 * The battery voltage DTCs (records 0D63AH low, 0D648H high): with the
 * ignition on, no jump or engine start, the main relay correct and the
 * vehicle moving, vb against its limits. Moved here from red.c, which
 * replaced red.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

#define result ZS_U8(dtc_test_result)

void Diag_DTC_VB(void)
{
    if (!FLAG(lv_igk) || FLAG(lv_es) || FLAG(lv_st) ||
        FLAG(lv_rly_main_err) || vs <= c_vs_min_vb_diag)
        return;
    result = vb < c_vb_l_diag ? 2 : 0;
    DTC_Update_Debounced(dtc_rec_vb_low__addr, DTC_DESC(DTC_ID_0x63_P0562_VB_LOW), c_abc_inc_vb, c_abc_max_vb);
    PUTFLAG(TST(dtc_status_work, 6), lv_vb_l_err);
    if (ZS_U8(dtc_done_vb_low) & 0x20)
        ZS_U16(dtc_ncpl_6_) &= 0xFFF7;
    result = vb > c_vb_h_diag ? 1 : 0;
    DTC_Update_Debounced(dtc_rec_vb_high__addr, DTC_DESC(DTC_ID_0x64_P0563_VB_HIGH), c_abc_inc_vb, c_abc_max_vb);
    PUTFLAG(TST(dtc_status_work, 6), lv_vb_h_err);
    if (ZS_U8(dtc_done_vb_high) & 0x20)
        ZS_U16(dtc_ncpl_6_) &= 0xFFEF;
}
