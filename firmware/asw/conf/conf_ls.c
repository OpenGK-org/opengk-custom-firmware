/*
 * Lambda sensor state groups by configuration (conf_lam, conf_cat_eff 1 =
 * the downstream sensor too). Replaces conf_ls.a66. Reset_LS_State_Group_4
 * is a pointer-table target; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/conf/conf.h"
#include "asw/lam/lam.h"
#include "asw/lo/lo.h"
#include "asw/vls/vls.h"

void Reset_LS_State_Group_4(void) __asm__("RESET_LS_STATE_GROUP_4");
void Reset_LS_Down_Carrier(void) __asm__("RESET_LS_DOWN_CARRIER");

void Reset_LS_State_Group_1(void)
{
    if (conf_lam == 0)
        return;
    Reset_Lam_Close();
    Reset_LS_Up();
    Calc_LSH_Up_State();
    if (conf_cat_eff == 1) {
        Reset_VLS_Down();
        Calc_LSH_Down_PWM();
    }
}

void Reset_LS_State_Group_2(void)
{
    if (conf_lam == 0)
        return;
    Init_LS_Up_Struct();
    Save_TI_Ad_Add_Mmv();
    Calc_LSH_Up_PWM();
    Reset_temp_dif_lsh_up_obd2();
    Calc_LS_Cur_Up();
    if (conf_cat_eff == 1) {
        Calc_Lam_Dly_CatFac();
        Init_LS_Down();
        Calc_LSH_Down_Ctl();
        Reset_temp_dif_lsh_down_obd2();
        Calc_LS_Cur_Down();
    }
}

void Reset_LS_State_Group_4(void)
{
    if (conf_lam == 0)
        return;
    Reset_lam_bank_1_lam_up_ti_ad_ad();
    if (conf_cat_eff == 1)
        Reset_Lam_Dly_T_Dly_I();
}

void Reset_LS_State_Group_3(void)
{
    if (conf_lam == 0)
        return;
    Reset_LS_Down_Carrier();
    Reset_Lam_Close();
    Calc_LSH_Up_PWM();
    Calc_LS_Cur_Up_2();
    if (conf_cat_eff == 1) {
        Calc_LSH_Down_Ctl();
        Calc_LS_Cur_Down_2();
    }
}

void Reset_LS_Down_Carrier(void)
{
    _putbit(0, ls_down_cur_carrier, 0);
    ZS_U8(ctr_ls_down_ready) = 0;
    _putbit(0, lv_cam_ad_di_ivvt, 10);
    lam_bank_1_ls_down_struct_ls_down_carrier = 0;
    ZS_U16(ctr_ad_dyw) = 0;
}
