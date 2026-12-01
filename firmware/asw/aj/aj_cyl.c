/*
 * Calculation groups of the cylinder task and the A/C coolant release
 * (lv_act_aj bit 15, with hysteresis). Replaces aj_cyl.a66. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void CylCalc_Group_1(void) __asm__("CYLCALC_GROUP_1");
void Set_lv_act_aj(void) __asm__("SET_LV_ACT_AJ");
void CylCalc_Group_2(void) __asm__("CYLCALC_GROUP_2");
void CylCalc_Group_3(void) __asm__("CYLCALC_GROUP_3");
void Lookup_Df389_Tia(void) __asm__("LOOKUP_DF389_TIA");
void Calc_Fac_IGA_Max_Knk(void) __asm__("CALC_FAC_IGA_MAX_KNK");
void Lookup_Dc3b5_TqAddCh(void) __asm__("LOOKUP_DC3B5_TQADDCH");
void Calc_N_SP_IS_Base(void) __asm__("CALC_N_SP_IS_BASE");
void Calc_IGA_TempFac(void) __asm__("CALC_IGA_TEMPFAC");
void Reset_cVar1_bb2(void) __asm__("RESET_CVAR1_BB2");
void Reset_sVar1_7f6(void) __asm__("RESET_SVAR1_7F6");
void Calc_Lamb_Ref_Add_TCO(void) __asm__("CALC_LAMB_REF_ADD_TCO");
void Calc_WallFilm_Seg_2(void) __asm__("CALC_WALLFILM_SEG_2");

void CylCalc_Group_1(void)
{
    Lookup_Df389_Tia();
    Calc_Fac_IGA_Max_Knk();
    if (lv_conf_mis & (1U << 2))
        Lookup_Dc3b5_TqAddCh();
}

void Set_lv_act_aj(void)
{
    if (!(lv_act_aj & (1U << 15))) {
        if (tco > c_tco_5_cfa)
            _putbit(1, lv_act_aj, 15);
    } else if ((unsigned char)sub_r12_13_ret_r4(c_tco_5_cfa, c_accout_tco_hys) > tco) {
        _putbit(0, lv_act_aj, 15);
    }
}

void CylCalc_Group_2(void)
{
    Calc_N_SP_IS_Base();
    Calc_IGA_TempFac();
    Reset_cVar1_bb2();
    Reset_sVar1_7f6();
    Calc_Lamb_Ref_Add_TCO();
}

void CylCalc_Group_3(void)
{
    Calc_WallFilm_Seg_2();
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia_ip_maf_fac_tia), tia);
    ZS_U8(lv_cyl_f393) = Get_IP_Byte_2D_Table(CAL_AT(ip_maf_fac_tia__tia));
}
