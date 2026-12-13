/*
 * Engine roughness per segment: threshold adaptation reset, the segment
 * step (the misfire chain, per-segment speed, MAF and time), the TPS and
 * A/C fade-out delay, the misfire counter filter. Replaces seg_er.a66.
 *
 * Calc_Mis_Detect_Cond, Calc_ER_Av_Seg, Diag_IV_Misfire, Calc_IV_Off_ER
 * and Calc_ER_Thd_Adapt_2 are near functions in this segment (CALLA).
 * The assembly's Div_U32_U32 divides a 16-bit value by 10
 * there. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/mis/mis.h"
#include "asw/seg/seg.h"
#include "bits.h"

#define iga lv_iga_dif_max_er
#define THD ((unsigned *)seg_ad_mmv_0___addr)
#define SEG_N ((unsigned *)mis_seg_n_0___addr)
#define SEG_MAF ((unsigned *)mis_seg_maf_0___addr)
#define SEG_T ((unsigned *)seg_t_mes_er_0___addr)
#define MIS_NEW ((unsigned *)ctr_mis_dc_cyl_0___addr)
#define MIS_AV ((unsigned *)ctr_mis_dc_mmv_cyl_0___addr)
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
    s = ZS_U8(seg_nr_prev);
    seg_nr_er = s;
    cyl_bit = (unsigned char)(1U << (s & 15));
    ZS_U16(mis_crank_seg) = SEG_N[seg_nr_er];
    ZS_U16(mis_maf_in) = SEG_MAF[seg_nr_er];
    SEG_N[seg_nr_er] = n_eng;
    SEG_MAF[seg_nr_er] = maf_word;
    Calc_Mis_Detect_Cond();
    Calc_ER_Av_Seg();
    Diag_IV_Misfire();
    Calc_Mis_Rate_Err();
    Calc_IV_Off_ER();
    if (seg_nr_er == 0) {
        Calc_ER_Thd_Adapt_2();
        Diag_DTC_T_Seg();
        _putbit(0, iga, 3);
    }
    SEG_T[seg_nr_er] = seg_t_mes;
    if (prev_state_iv & cyl_bit)
        cfg |= cyl_bit;
    else
        cfg &= (unsigned char)~cyl_bit;
}

void Lookup_Fac_Thd_Er_Tco_Ch(void)
{
    ZS_U8(fac_thd_er_tco_ch) = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(TST(abs_def, 4) ? 0x5088 : 0x507C), tco,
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
    if (Get_IP_Byte_2D_Table(CAL_AT(ip_tps_grd_max_er__tps)) < ZS_U8(tps_grd_abs) && d < c_tps_grd_dly_er)
        d = c_tps_grd_dly_er;
    if (TST(state_out_fault, 14) != TST(iga, 1)) {
        _putbit(TST(state_out_fault, 14), iga, 1);
        if (d < c_accout_dly_er)
            d = c_accout_dly_er;
    }
    dly = d;
}

void Dec_T_Seg_Ad_Dly(void)
{
    if (ZS_U8(t_seg_ad_dly) != 0)
        ZS_U8(t_seg_ad_dly)--;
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
