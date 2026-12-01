/*
 * The lambda roughness adaptation. Replaces lamb_er.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Lamb_ER_Adapt(void) __asm__("CALC_LAMB_ER_ADAPT");
void Lookup_Lamb_ER_Ad_Fac(void) __asm__("LOOKUP_LAMB_ER_AD_FAC");
void Reset_ti_er_ad_f4a(void) __asm__("RESET_TI_ER_AD_F4A");
void Set_ti_er_ad_f5c(void) __asm__("SET_TI_ER_AD_F5C");

#define BIT(n) (1U << (n))
#define fac   ZS_S16(lv_lam_c572)      /* the coolant temperature factor */
#define clc   lamb_er_ad_clc
#define cor   lamb_er_ad_cor
#define ctr   lamb_er_ad_cor_dly_ctr
/* lv_ct: bit 9 adaptation running, 8 at a limit, 7 adapting (flags
   through _putbit: compiler issue 33) */

void Reset_ti_er_ad_f4a(void)
{
    ti_er_ad = 0x8000;
    ctr = 0;
    _putbit(0, lv_ct, 7);
    _putbit(0, lv_ct, 8);
}

void Set_ti_er_ad_f5c(void)
{
    ti_er_ad = 0x8000;
}

/* While enabled (lv_carb_err bit 14): the adaptation step for the
   roughness (the idle one during the diagnosis, offset 8000H) once the
   delay has run out, else the delay counts down; the adaptation value
   (times the temperature factor) at a limit with the step pointing out
   of it stops it, otherwise it moves by the step times its map's factor
   unless an error or state stops it; its limited value gives the
   injection correction 800H / (1000H - add) */
void Calc_Lamb_ER_Adapt(void)
{
    int v, c;

    if (!(lv_carb_err & BIT(14))) {
        _putbit(0, lv_ct, 9);
        Reset_ti_er_ad_f4a();
        return;
    }
    if (!(lv_ct & BIT(9))) {
        _putbit(1, lv_ct, 9);
        clc = lamb_er_ad_mem;
    }
    if (!ctr) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_er_std_av_lamb_er_ad), (unsigned)er_std_av_sword_1_ + 0x8000U);
        c = (int)(((lv_cdn_diag_maf_dif_ch_int & BIT(14))
                       ? Get_IP_Word_2D_Table(CAL_AT(ip_lamb_er_ad_cor_is__er_std_av))
                       : Get_IP_Word_2D_Table(CAL_AT(ip_lamb_er_ad_cor__er_std_av))) + 0x8000U);
        if (c) {
            cor = c;
            ctr = c_lamb_er_ad_cor_dly;
        }
    } else {
        cor = 0;
        ctr = sub_r12_r13_rets_r4(ctr, c_lamb_er_ad_cor_dec);
    }
    v = Mul_Q15_Sat_Signed(clc, (unsigned)fac);
    if ((v <= c_lamb_er_ad_bol && cor < 0) || (v >= c_lamb_er_ad_tol && cor > 0)) {
        _putbit(1, lv_ct, 8);
        _putbit(0, lv_ct, 7);
    } else {
        _putbit(0, lv_ct, 8);
        if ((lv_err_tps_det & BIT(2)) || (lv_cdn_diag_maf_dif_ch_int & BIT(13)) || (lv_ct & (BIT(4) | BIT(1)))) {
            _putbit(0, lv_ct, 7);
        } else {
            _putbit(1, lv_ct, 7);
            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_lamb_er_ad_cor_fac), maf_word);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_lamb_er_ad_cor_fac), n_32);
            clc = Sat_Add_S16(clc, Mul_Q15_Sat_Signed(cor, Get_IP_Word_3D_Table(
                                                              CAL_AT(ip_lamb_er_ad_cor_fac__maf__n_32))));
        }
    }
    lamb_er_ad_lim = Mul_Q15_Sat_Signed(clc, (unsigned)fac);
    lamb_er_ad_add = lamb_er_ad_lim > c_lamb_er_ad_tol   ? c_lamb_er_ad_tol
                     : lamb_er_ad_lim < c_lamb_er_ad_bol ? c_lamb_er_ad_bol
                                                         : lamb_er_ad_lim;
    ti_er_ad = Div_Frac_U16_Q16(0x800, Sub_Floor0_S16(0x1000, (unsigned)lamb_er_ad_add));
}

/* the temperature factor for the coolant temperature */
void Lookup_Lamb_ER_Ad_Fac(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_lamb_er_ad_fac), tco);
    fac = (int)Get_IP_Word_2D_Table(CAL_AT(ip_lamb_er_ad_fac__tco));
}
