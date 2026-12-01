/*
 * Lambda sensor state groups by configuration (conf_lam, conf_cat_eff 1 =
 * the downstream sensor too). Replaces conf_ls.a66. Reset_LS_State_Group_4
 * is a pointer-table target; callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Reset_LS_State_Group_1(void) __asm__("RESET_LS_STATE_GROUP_1");
void Reset_LS_State_Group_2(void) __asm__("RESET_LS_STATE_GROUP_2");
void Reset_LS_State_Group_3(void) __asm__("RESET_LS_STATE_GROUP_3");
void Reset_LS_State_Group_4(void) __asm__("RESET_LS_STATE_GROUP_4");
void Reset_Dfd68_03e(void) __asm__("RESET_DFD68_03E");
void Calc_LSH_Down_Ctl(void) __asm__("CALC_LSH_DOWN_CTL");
void Calc_LSH_Down_PWM(void) __asm__("CALC_LSH_DOWN_PWM");
void Calc_LSH_Up_PWM(void) __asm__("CALC_LSH_UP_PWM");
void Calc_LSH_Up_State(void) __asm__("CALC_LSH_UP_STATE");
void Calc_LS_Cur_Down(void) __asm__("CALC_LS_CUR_DOWN");
void Calc_LS_Cur_Down_2(void) __asm__("CALC_LS_CUR_DOWN_2");
void Calc_LS_Cur_Up(void) __asm__("CALC_LS_CUR_UP");
void Calc_LS_Cur_Up_2(void) __asm__("CALC_LS_CUR_UP_2");
void Calc_Lam_Dly_CatFac(void) __asm__("CALC_LAM_DLY_CATFAC");
void Init_LS_Down(void) __asm__("INIT_LS_DOWN");
void Init_LS_Up_Struct(void) __asm__("INIT_LS_UP_STRUCT");
void Reset_Dc788_c76(void) __asm__("RESET_DC788_C76");
void Reset_Dc79e_8fa(void) __asm__("RESET_DC79E_8FA");
void Reset_Dfd66_c88(void) __asm__("RESET_DFD66_C88");
void Reset_Dfd68_050(void) __asm__("RESET_DFD68_050");
void Reset_Dfd6a_070(void) __asm__("RESET_DFD6A_070");
void Reset_lam_bank_1_lam_up_ti_ad_ad_c6c(void) __asm__("RESET_LAM_BANK_1_LAM_UP_TI_AD_AD_C6C");
void Reset_temp_dif_lsh_down_obd2_08e(void) __asm__("RESET_TEMP_DIF_LSH_DOWN_OBD2_08E");
void Reset_temp_dif_lsh_up_obd2_66c(void) __asm__("RESET_TEMP_DIF_LSH_UP_OBD2_66C");

void Reset_LS_State_Group_1(void)
{
    if (conf_lam == 0)
        return;
    Reset_Dfd66_c88();
    Reset_Dfd6a_070();
    Calc_LSH_Up_State();
    if (conf_cat_eff == 1) {
        Reset_Dfd68_050();
        Calc_LSH_Down_PWM();
    }
}

void Reset_LS_State_Group_2(void)
{
    if (conf_lam == 0)
        return;
    Init_LS_Up_Struct();
    Reset_Dc788_c76();
    Calc_LSH_Up_PWM();
    Reset_temp_dif_lsh_up_obd2_66c();
    Calc_LS_Cur_Up();
    if (conf_cat_eff == 1) {
        Calc_Lam_Dly_CatFac();
        Init_LS_Down();
        Calc_LSH_Down_Ctl();
        Reset_temp_dif_lsh_down_obd2_08e();
        Calc_LS_Cur_Down();
    }
}

void Reset_LS_State_Group_4(void)
{
    if (conf_lam == 0)
        return;
    Reset_lam_bank_1_lam_up_ti_ad_ad_c6c();
    if (conf_cat_eff == 1)
        Reset_Dc79e_8fa();
}

void Reset_LS_State_Group_3(void)
{
    if (conf_lam == 0)
        return;
    Reset_Dfd68_03e();
    Reset_Dfd66_c88();
    Calc_LSH_Up_PWM();
    Calc_LS_Cur_Up_2();
    if (conf_cat_eff == 1) {
        Calc_LSH_Down_Ctl();
        Calc_LS_Cur_Down_2();
    }
}

void Reset_Dfd68_03e(void)
{
    _putbit(0, diag_fd68, 0);
    ZS_U8(g_c244) = 0;
    _putbit(0, lv_cam_ad_di_ivvt, 10);
    lam_bank_1_ls_down_struct_ls_down_carrier = 0;
    ZS_U16(lv_lam_c744) = 0;
}
