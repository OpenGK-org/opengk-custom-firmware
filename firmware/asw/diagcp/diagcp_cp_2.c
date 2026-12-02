/*
 * Purge system diagnosis arithmetic: the pressure model term per sample,
 * the leak scale, the volume and its correction, and the closed-loop
 * mean and fuel add of the purge test. Replaces diagcp_cp_2.a66. All are
 * near functions (CALLA in this segment). Calc_DiagCP_Dtp's and
 * Calc_DiagCP_Scale's callers read R4:R5 / R4, the volume functions' R4
 * and RL4 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

long _near Calc_DiagCP_Dtp(int dtp, unsigned n, long acc) __asm__("CALC_DIAGCP_DTP");
unsigned _near Calc_DiagCP_Scale(long x) __asm__("CALC_DIAGCP_SCALE");
unsigned _near DiagCP_Calc_Vol(unsigned ar) __asm__("DIAGCP_CALC_VOL");
unsigned char _near Lookup_DiagCP_Vol(unsigned ar) __asm__("LOOKUP_DIAGCP_VOL");
void _near DiagCP_Calc_ClMmv(void) __asm__("DIAGCP_CALC_CLMMV");

/* acc + (tot_sum_dtp - 1 - 2n) * the model pressure at dtp, signed */
long _near Calc_DiagCP_Dtp(int dtp, unsigned n, long acc)
{
    int m;
    unsigned mag;
    long p;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_dtp__diagcp_mdl_dtp), (unsigned)dtp + 0x8000U);
    m = (int)(Get_IP_Word_2D_Table(CAL_AT(ip_diagcp_mdl_dtp)) + 0x8000U);
    mag = m < 0 ? 0U - (unsigned)m : (unsigned)m;
    p = Mul_S16_S32((int)Sat_Sub_S16_v2(tot_sum_dtp - 1, n << 1), mag);
    if (m < 0)
        p = (long)(0UL - (unsigned long)p);
    return Sat_Add_S32(acc, p);
}

/* |x| (limited to 28 bits) * 8 over tot_sum_dtp^2 + tot_sum_dtp (>> 11),
   over 5 */
unsigned _near Calc_DiagCP_Scale(long x)
{
    unsigned t = tot_sum_dtp;
    unsigned long u, d;

    if ((int)(x >> 16) > 0x0FFF)
        x = 0x0FFFFFFFL;
    else if ((int)(x >> 16) < (int)0xF000)
        x = (long)0xF0000000UL;
    u = x < 0 ? 0UL - (unsigned long)x : (unsigned long)x;
    d = MulAdd_U32_Sat((unsigned long)t * t, t) >> 11;
    return (unsigned)Div_U32_U16_Round32(Div_U32_U16_Round32(u << 3, (unsigned)d), 5);
}

unsigned _near DiagCP_Calc_Vol(unsigned ar)
{
    unsigned char cor, f;
    unsigned s;
    unsigned long q;

    if (ZS_U8(g_c396) == 1)
        diagcp_vol = (unsigned char)(ZS_U16(cp_vsdiag_lim) >> 8);
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_diagcp_vol__diagcp_vol_cor), diagcp_vol);
    cor = Get_IP_Byte_2D_Table(CAL_AT(ip_diagcp_vol_cor));
    diagcp_vol_cor = cor;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tam_ip_fac_tam_amp_diagcp), tam);
    Get_IP_Word_X_Axis(CAL_AT(ldp_amp_ip_fac_tam_amp_diagcp), amp);
    f = Get_IP_Byte_3D_Table(CAL_AT(ip_fac_tam_amp_diagcp));
    Get_IP_Word_Y_Axis(CAL_AT(ldp_amp__sqrt_amp), amp);
    s = Get_IP_Word_2D_Table(CAL_AT(ip_sqrt_amp));
    q = Div_U32_U16_Round32((unsigned long)(unsigned)(f * cor) * ar, s);
    return q > 0xFFFF ? 0xFFFF : (unsigned)q;
}

unsigned char _near Lookup_DiagCP_Vol(unsigned ar)
{
    Get_IP_Word_Y_Axis(CAL_AT(ldp_diagcp_ar__fac_sqrt_diagcp_ar), ar);
    return Get_IP_Byte_2D_Table(CAL_AT(ip_fac_sqrt_diagcp_ar));
}

void _near DiagCP_Calc_ClMmv(void)
{
    if (!(lv_act_diagcps & (1U << 3))) {
        cl_mmv_diagcp = 0;
        ti_add_ad_diagcp = 0;
        return;
    }
    cl_mmv_diagcp = Mul_Frac_Sat_x2((lv_fcut_fast & (1U << 10)) ? cl_mmv_norm_purge_end : cl_mmv,
                                    c_fac_ti_diagcp);
    ti_add_ad_diagcp = multipied_r12_r13_UGT_r14_rets_r4(
        Mul_Shift_U16_Sat32(maf_cps_dly, cl_mmv_diagcp, 13) >> 4, c_iv_cp >> 5, n_C93C);
}
