/*
 * Exhaust pressure model prs_ex and the segment time. Replaces ex.a66.
 * Calc_Seg_T_Mes is a pointer-table target; callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_prs_ex(void) __asm__("CALC_PRS_EX");
void Calc_prs_ex_c47b(void) __asm__("CALC_PRS_EX_C47B");
void Calc_Seg_T_Mes(void) __asm__("CALC_SEG_T_MES");
void Set_state_iv(void) __asm__("SET_STATE_IV");
void Calc_ER_Seg_Nr(void) __asm__("CALC_ER_SEG_NR");
void Calc_Drv0_Er_Osc(void) __asm__("CALC_DRV0_ER_OSC");

void Calc_prs_ex(void)
{
    prs_ex = amp;
}

/* prs_ex follows amp plus a load term (maf_thr squared over the maps),
   filtered by c_fac_prs_ex */
void Calc_prs_ex_c47b(void)
{
    unsigned char f;
    unsigned v;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_amp), amp);
    f = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_prs_ex));
    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_thr), maf_thr);
    v = Mul_Frac_Sat_x2(Get_IP_Word_2D_Table(CAL_AT(ip_fac_load)), f);
    v = Mul_Shift_U16_Sat32(maf_thr, v, 9);
    v = Mul_Shift_U16_Sat32(maf_thr, v, 13);
    v = Add_r12_r13_Return_r4(amp, v);
    v = Sat_Sub_S16_v2(v, prs_ex);
    prs_ex = Sat_Add_S16_v2(prs_ex, Mul_S16_Hi((int)v, c_fac_prs_ex));
}

/* seg_t_mes = seg_t_mes_bas * 2/3 (AAAAh, Q15), FFFFh from C000h */
void Calc_Seg_T_Mes(void)
{
    if (seg_t_mes_bas > 0xBFFF)
        seg_t_mes = 0xFFFF;
    else
        seg_t_mes = (unsigned)((unsigned long)seg_t_mes_bas * 0xAAAAU >> 15);
    state_iv = prev_state_iv;
    state_iv_mis = prev_state_iv;
    Calc_ER_Seg_Nr();
    Calc_Drv0_Er_Osc();
}

void Set_state_iv(void)
{
    state_iv = prev_state_iv;
}
