/*
 * The VIN-programmed diagnosis and crank/cam error resets. Replaces vin.a66.
 *
 * The VIN is 17 bytes at 3E1DH in page 0 (the bootloader's), erased FFh;
 * lv_crk_tooth_err bit 11 says one is programmed. Without it (when the
 * MIL family sample is 3 and the coding asks) DTC 0x44 (ECU) is reported
 * at once; with it a reported one is cleared. Find_Fmy_Slot uses R8 as it
 * arrives when the code isn't listed, the caller's R8: this C leaves R8
 * alone. Set_Dc341_ec8 is a pointer-table target; callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_Dcdc2_eb0(void) __asm__("RESET_DCDC2_EB0");
void Set_Dc341_ec8(void) __asm__("SET_DC341_EC8");
void Reset_lv_crk_tooth_err_ece(void) __asm__("RESET_LV_CRK_TOOTH_ERR_ECE");
void Set_Conf_VIN_Diag(void) __asm__("SET_CONF_VIN_DIAG");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Find_Fmy_Slot(unsigned code) __asm__("FIND_FMY_SLOT");
void Find_DTC_By_Status(unsigned code) __asm__("FIND_DTC_BY_STATUS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define VIN(i) (*(const unsigned char _far *)_mkfp(0x3E1DU + (i), 0))

void Reset_Dcdc2_eb0(void)
{
    ZS_U16(diag_cdc2) = cam_1_edge_ctr;
    _putbit(0, lv_crk_tooth_err, 10);
    ZS_U8(diag_c340) = (unsigned char)((c_abc_max_cam >> 1) + 1);
}

void Set_Dc341_ec8(void)
{
    ZS_U8(crank_tim_0) = 0;
}

void Reset_lv_crk_tooth_err_ece(void)
{
    _putbit(0, lv_crk_tooth_err, 9);
    nr_pat_eng_rev = 0;
}

void Set_Conf_VIN_Diag(void)
{
    unsigned char c = c_conf_vin_diag;
    unsigned i;

    conf_vin_diag = c;
    if (!TST(can_fd58, 9) || TST(lv_crk_tooth_err, 11) || conf_mil_fmy_sam != 3 || c == 0)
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
        ZS_U8(diag_d494) = 3;
        ZS_U8(diag_d492) = 0x2C;
        DTC_Update_Immediate(0xD488, 0x5806);
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, 4);
        if (ZS_U8(diag_d492) & 0x20)
            ZS_U16(dtc_st_grp_ecu) &= 0xFFEF;
    } else if (TST(lv_ecu_err, 4)) {
        _putbit(0, lv_ecu_err, 4);
        Find_Fmy_Slot(0x44);
        Find_DTC_By_Status(0x44);
    }
}
