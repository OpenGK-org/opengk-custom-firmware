/*
 * The VIN-programmed diagnosis and crank/cam error resets. Replaces vin.a66.
 *
 * The VIN is 17 bytes at 3E1DH in page 0 (the bootloader's), erased FFh;
 * lv_crk_tooth_err bit 11 says one is programmed. Without it (when the
 * MIL family sample is 3 and the coding asks) DTC 0x44 (ECU) is reported
 * at once; with it a reported one is cleared. Find_Fmy_Slot deletes the
 * slot in R8 when the code isn't listed: the assembly left it as it arrived
 * from the scheduler, so Set_Conf_VIN_Diag and Sched_Diag_Tasks (cop.c)
 * take it as a parameter and pass it on. Reset_Abc_Crk is a pointer-table
 * target; callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/diag/diag.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

void Reset_Abc_Crk(void) __asm__("RESET_ABC_CRK");

#define VIN(i) (*(const unsigned char _far *)_mkfp(0x3E1DU + (i), 0))

void Reset_Cam_Edge_Diag(void)
{
    ZS_U16(cam_1_edge_ctr_prev) = cam_1_edge_ctr;
    _putbit(0, lv_crk_tooth_err, 10);
    ZS_U8(abc_cam) = (unsigned char)((c_abc_max_cam >> 1) + 1);
}

void Reset_Abc_Crk(void)
{
    ZS_U8(abc_crk) = 0;
}

void Reset_lv_crk_tooth_err(void)
{
    PUTFLAG(0, lv_eng_rev);
    nr_pat_eng_rev = 0;
}

void Set_Conf_VIN_Diag(unsigned r8 __attribute__((c166_regparam("R8"))))
{
    unsigned char c = c_conf_vin_diag;
    unsigned i;

    conf_vin_diag = c;
    if (!FLAG(lv_igk) || TST(lv_crk_tooth_err, 11) || conf_mil_fmy_sam != 3 || c == 0)
        return;
    for (i = 0; i < 17; i++) {
        if (VIN(i) != 0xFF) {
            _putbit(1, lv_crk_tooth_err, 11);
            break;
        }
        _putbit(0, lv_crk_tooth_err, 11);
    }
    if (!TST(lv_crk_tooth_err, 11)) {
        ZS_U8(dtc_test_result) = 8;
        ZS_U8(dtc_trip_vin) = 3;
        ZS_U8(dtc_done_vin) = 0x2C;
        DTC_Update_Immediate(dtc_rec_vin__addr, DTC_DESC(DTC_ID_0x44_P0630_VIN));
        PUTFLAG(TST(dtc_status_work, 6), lv_vin_diag_err);
        if (ZS_U8(dtc_done_vin) & 0x20)
            ZS_U16(dtc_ncpl_4_) &= 0xFFEF;
    } else if (FLAG(lv_vin_diag_err)) {
        PUTFLAG(0, lv_vin_diag_err);
        Find_Fmy_Slot(0x44, r8);
        Find_DTC_By_Status(0x44);
    }
}
