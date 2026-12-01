/*
 * Lambda efficiencies, the coolant temperature lambda enrichment and the
 * cam set point after start. Replaces lamb_afl.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cam_Sp_AFL(void) __asm__("CALC_CAM_SP_AFL");
void Reset_Eff_Lamb(void) __asm__("RESET_EFF_LAMB");
void Calc_Eff_Lamb(void) __asm__("CALC_EFF_LAMB");
void Calc_Lamb_Ref_Add_TCO(void) __asm__("CALC_LAMB_REF_ADD_TCO");

void Calc_Cam_Sp_AFL(void)
{
    if (!ivvt_in_1_struct_ivvt_lv_inh_ivvt)
        ivvt_in_struct_sp_afl_ivvt_cam_sp_clc_afl_ivvt = c_cam_ini_in;
}

void Reset_Eff_Lamb(void)
{
    eff_lamb_min = 0x8000;
    eff_lamb_av = 0x8000;
    eff_lamb_bas_cor = 0x8000;
    lamb_ref_cor = 0x400;
}

/* the lambda efficiency for a lambda difference (offset 8000H) */
static __attribute__((noinline)) unsigned eff_lamb(unsigned dif)
{
    Get_IP_Word_Y_Axis(CAL_AT(ldp_lamb_dif__eff_lamb), dif + 0x8000U);
    return Get_IP_Word_2D_Table(CAL_AT(ip_eff_lamb__lamb_dif));
}

/* The reference lambda for the speed and load plus the temperature
   enrichment (r, saturated; lamb_ref_cor at most 7FFFh); then for the
   measured, set point, maximum and purge set point lambdas their
   difference from r and its efficiency */
void Calc_Eff_Lamb(void)
{
    unsigned r;

    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n__lamb_ref), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_maf__lamb_ref), ZS_U8(lv_iga_cc2b));
    lamb_ref = Get_IP_Word_3D_Table(CAL_AT(ip_lamb_ref__n__maf));
    r = Sat_Add_S16_v2(lamb_ref, lamb_ref_add_tco);
    lamb_ref_cor = r < 0x7FFF ? r : 0x7FFF;
    lamb_dif_bas = (int)Sat_Sub_S16_v2(ZS_U16(lamb_mv), r);
    eff_lamb_bas_cor = eff_lamb((unsigned)lamb_dif_bas);
    lamb_dif_av = (int)Sat_Sub_S16_v2(lamb_sp, r);
    eff_lamb_av = eff_lamb((unsigned)lamb_dif_av);
    lamb_dif_max = (int)Sat_Sub_S16_v2(ZS_U16(lamb_mv_max), r);
    eff_lamb_min = eff_lamb((unsigned)lamb_dif_max);
    lamb_dif_sp_bas = (int)Sat_Sub_S16_v2(ZS_U16(lamb_sp_cp), r);
    eff_lamb_sp_bas = eff_lamb((unsigned)lamb_dif_sp_bas);
}

/* the lambda enrichment for the coolant temperature (offset 8000H) */
void Calc_Lamb_Ref_Add_TCO(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco__lamb_ref_add), tco);
    lamb_ref_add_tco = (int)(Get_IP_Word_2D_Table(CAL_AT(ip_lamb_ref_add__tco)) + 0x8000U);
}
