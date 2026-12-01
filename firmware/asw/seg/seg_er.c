/*
 * Engine roughness per segment: threshold adaptation reset, the segment
 * step (the misfire chain, per-segment speed, MAF and time), the TPS and
 * A/C fade-out delay, the misfire counter filter. Replaces seg_er.a66.
 *
 * Calc_Mis_Detect_Cond, Calc_ER_Av_Seg, Diag_IV_Misfire, Calc_IV_Off_ER
 * and Calc_ER_Thd_Adapt_2 are near functions in this segment (CALLA).
 * The assembly's Calc_CtrlModule_Voltage divides a 16-bit value by 10
 * there. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_ER_Thd_Adapt(void) __asm__("CALC_ER_THD_ADAPT");
void Calc_ER_Seg_Ad(void) __asm__("CALC_ER_SEG_AD");
void Calc_ER_Seg_Nr(void) __asm__("CALC_ER_SEG_NR");
void Lookup_Dc3b5_TqAddCh(void) __asm__("LOOKUP_DC3B5_TQADDCH");
void Calc_Mis_FadeOut_TPS(void) __asm__("CALC_MIS_FADEOUT_TPS");
void Dec_Dc3b8(void) __asm__("DEC_DC3B8");
void Calc_Mis_Ctr_Voltage(void) __asm__("CALC_MIS_CTR_VOLTAGE");
void _near Calc_Mis_Detect_Cond(void) __asm__("CALC_MIS_DETECT_COND");
void _near Calc_ER_Av_Seg(void) __asm__("CALC_ER_AV_SEG");
void _near Diag_IV_Misfire(void) __asm__("DIAG_IV_MISFIRE");
void _near Calc_IV_Off_ER(void) __asm__("CALC_IV_OFF_ER");
void _near Calc_ER_Thd_Adapt_2(void) __asm__("CALC_ER_THD_ADAPT_2");
void Calc_Mis_Rate_Err(void) __asm__("CALC_MIS_RATE_ERR");
void Diag_DTC_dd496(void) __asm__("DIAG_DTC_DD496");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define iga lv_iga_dif_max_er
#define THD ((unsigned *)0xF818U)
#define SEG_N ((unsigned *)0xD078U)
#define SEG_MAF ((unsigned *)0xD080U)
#define SEG_T ((unsigned *)0xD066U)
#define MIS_NEW ((unsigned *)0xD096U)
#define MIS_AV ((unsigned *)0xD09EU)
#define inh ZS_U8(mis_segt_inh)
#define cfg ZS_U8(mis_er_cfg)
#define cyl_bit ZS_U8(mis_er_cyl_bit)
#define dly ZS_U16(mis_maf_dif_dly)

void Calc_ER_Thd_Adapt(void)
{
    unsigned i;

    for (i = 0; i < 4; i++)
        THD[i] = 0;
    _putbit(0, iga, 0);
    _putbit(1, iga, 3);
    _putbit(0, lv_act_diagcps, 14);
    fac_thd_ad_er = c_crk_dif_max_er << 4;
}

void Calc_ER_Seg_Ad(void)
{
    inh = 9;
    seg_ad_mmv_0_ = 0;
    if (fac_thd_ad_er == 0)
        _putbit(1, iga, 0);
    cfg = 0x0F;
    _putbit(1, iga, 3);
    _putbit(0, lv_act_diagcps, 14);
}

void Calc_ER_Seg_Nr(void)
{
    unsigned char s;

    if (inh != 0)
        inh--;
    s = ZS_U8(g_c250);
    seg_nr_er = s;
    cyl_bit = (unsigned char)(1U << (s & 15));
    ZS_U16(mis_crank_seg) = SEG_N[seg_nr_er];
    ZS_U16(mis_maf_in) = SEG_MAF[seg_nr_er];
    SEG_N[seg_nr_er] = n_C93C;
    SEG_MAF[seg_nr_er] = maf_word;
    Calc_Mis_Detect_Cond();
    Calc_ER_Av_Seg();
    Diag_IV_Misfire();
    Calc_Mis_Rate_Err();
    Calc_IV_Off_ER();
    if (seg_nr_er == 0) {
        Calc_ER_Thd_Adapt_2();
        Diag_DTC_dd496();
        _putbit(0, iga, 3);
    }
    SEG_T[seg_nr_er] = seg_t_mes;
    if (prev_state_iv & cyl_bit)
        cfg |= cyl_bit;
    else
        cfg &= (unsigned char)~cyl_bit;
}

void Lookup_Dc3b5_TqAddCh(void)
{
    ZS_U8(g_c3b5) = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(TST(abs_def, 4) ? 0x5088 : 0x507C), tco,
                                                          (unsigned)tq_add_ch + 0x8000U);
}

/* the delay counts down; a throttle gradient over its maximum, or the A/C
   switching, holds it at least at their delays */
void Calc_Mis_FadeOut_TPS(void)
{
    unsigned d = dly;

    if (d != 0)
        d--;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tps__tps_grd_max_er), tps);
    if (Get_IP_Byte_2D_Table(CAL_AT(ip_tps_grd_max_er__tps)) < ZS_U8(lv_tps_f4b6) && d < c_tps_grd_dly_er)
        d = c_tps_grd_dly_er;
    if (TST(state_out_fault, 14) != TST(iga, 1)) {
        _putbit(TST(state_out_fault, 14), iga, 1);
        if (d < c_accout_dly_er)
            d = c_accout_dly_er;
    }
    dly = d;
}

void Dec_Dc3b8(void)
{
    if (ZS_U8(g_c3b8) != 0)
        ZS_U8(g_c3b8)--;
}

/* each cylinder's average: (9 * average + new count) / 10 */
void Calc_Mis_Ctr_Voltage(void)
{
    unsigned i;

    for (i = 0; i < 4; i++) {
        MIS_AV[i] = (unsigned)(MIS_AV[i] * 9U + MIS_NEW[i]) / 10U;
        MIS_NEW[i] = 0;
    }
    ctr_mis_tot_dc = 0;
}
