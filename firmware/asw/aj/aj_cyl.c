/*
 * Calculation groups of the cylinder task and the A/C coolant release
 * (lv_act_aj bit 15, with hysteresis). Replaces aj_cyl.a66. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/aj/aj.h"
#include "asw/asw.h"
#include "asw/iga/iga.h"
#include "asw/is/is.h"
#include "asw/knk/knk.h"
#include "asw/lamb/lamb.h"
#include "asw/seg/seg.h"

void CylCalc_Group_1(void)
{
    Lookup_IGA_Tra_Fac();
    Calc_Fac_IGA_Max_Knk();
    if (lv_conf_mis & (1U << 2))
        Lookup_Fac_Thd_Er_Tco_Ch();
}

void Set_lv_act_aj(void)
{
    if (!(lv_act_aj & (1U << 15))) {
        if (tco > c_tco_5_cfa)
            _putbit(1, lv_act_aj, 15);
    } else if ((unsigned char)Sat_Sub_U8(c_tco_5_cfa, c_accout_tco_hys) > tco) {
        _putbit(0, lv_act_aj, 15);
    }
}

void CylCalc_Group_2(void)
{
    Calc_N_SP_IS_Base();
    Calc_IGA_TempFac();
    Calc_IGA_Min_Tco_Cor();
    Calc_TQFR_Add();
    Calc_Lamb_Ref_Add_TCO();
}

void CylCalc_Group_3(void)
{
    Calc_WallFilm_Seg_2();
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia_ip_maf_fac_tia), tia);
    ZS_U8(maf_fac_tia) = Get_IP_Byte_2D_Table(CAL_AT(ip_maf_fac_tia__tia));
}
