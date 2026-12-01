/*
 * Fuel consumption output: the injection time sum (fco), its pulses on
 * CC29 (one per 2710000h, at most 5 a call) and the manifold-fill recovery
 * time ti_rfu. Replaces fco.a66.
 *
 * The injection time counters are a pair of longs at 0FA28H, picked by
 * inj_cc_3 bit 0 and read again until inj_cc_3 holds still (the interrupt
 * writes them). The assembly's Calc_CtrlModule_Voltage (misc_div.a66)
 * divides by 2710000h exactly (floor). Lookup_Alti_Cor_MMV's callers read
 * RL4; the others' read no registers (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_tco_rest_6ba(void) __asm__("RESET_TCO_REST_6BA");
void Set_lv_maf_trim(void) __asm__("SET_LV_MAF_TRIM");
unsigned char Lookup_Alti_Cor_MMV(void) __asm__("LOOKUP_ALTI_COR_MMV");
void Calc_FCO(void) __asm__("CALC_FCO");
void Calc_TI_RFU(void) __asm__("CALC_TI_RFU");
void Set_Output_CC29(unsigned n) __asm__("SET_OUTPUT_CC29");

#define TI_CTR ((volatile unsigned long *)0xFA28U)
#define inj (*(volatile unsigned char *)inj_cc_3__addr)
#define acc ZS_U32(fco_acc_lo)
#define rest ZS_U32(lv_ti_f8b6)
#define sum ZS_U32(lv_ti_f89c)

void Reset_tco_rest_6ba(void)
{
    ZS_U8(tco_rest) = 0xFF;
    _putbit(0, ZS_U16(lv_maf_trim), 5);
}

void Set_lv_maf_trim(void)
{
    _putbit(0, ZS_U16(lv_maf_trim), 2);
    _putbit(0, ZS_U16(lv_maf_trim), 6);
    ZS_U16(maf_wf_init) = 0;
    if (pwl_dly_ctr != 0)
        pwl_dly_ctr--;
}

unsigned char Lookup_Alti_Cor_MMV(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_maf_fac_alti_mmv_ip_ti_fac), maf_fac_alti_mmv);
    return Get_IP_Byte_2D_Table(CAL_AT(ip_ti_fac_alti__maf_fac_alti_mm));
}

void Calc_FCO(void)
{
    unsigned char c;
    unsigned long t, d;
    unsigned n;

    Calc_TI_RFU();
    do {
        c = inj;
        t = TI_CTR[c & 1];
    } while (c != inj);
    d = t - acc;
    if (d > 0xFFFF)
        d = 0xFFFF;
    acc += d;
    n = d > 0xBFFF ? 0xFFFF : (unsigned)(d * 0xAAAAU >> 15);
    sum = Sat_Add_U32(rest, MulAdd_U32_Sat(
                                Div_U32_U16_Round32((unsigned long)c_fco_fac << 15, ZS_U16(ti_rfu)) >> 2,
                                n));
    if (ZS_U16(fco_word_1_) < 0x271) {
        rest = sum;
        ZS_U8(fco_nr) = 0;
        return;
    }
    n = ZS_U16(fco_word_1_) / 0x271U;      /* sum / 2710000h, floor */
    ZS_U8(fco_nr) = n > 5 ? 5 : (unsigned char)n;
    Set_Output_CC29(ZS_U8(fco_nr));
    rest = sum - ((unsigned long)(ZS_U8(fco_nr) * 0x271U) << 16);
}

void Calc_TI_RFU(void)
{
    unsigned d = sub_r12_r13_rets_r4(ZS_U16(amp), ZS_U16(map_fg_pred));

    ZS_U16(amp_map_dif) = d;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_amp_map_dif_ip_ti_rfu), d);
    ZS_U16(ti_rfu) = Get_IP_Word_2D_Table(CAL_AT(ip_ti_rfu__amp_map_dif));
}
