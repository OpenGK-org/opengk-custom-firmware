/*
 * Engine roughness: its standard deviation per segment and the average
 * deviation above the threshold, and the ignition adaptation from it;
 * the clutch torque-request hysteresis. Replaces iga_er.a66.
 *
 * Per segment (seg_nr_er) at 0C538H the scaled roughness, at 0C540H its
 * filtered value (a long), at 0C550H the deviation and at 0C558H
 * (er_std_0_..3_) the weighted deviation. The average er_std_av is the
 * long g_c534 (low word) : er_std_av_sword_1_. lv_ct bits: 0 the clutch
 * request below the idle threshold, 1 the adaptation learns, 2 at its
 * limit, 3 it runs, 4/5 the roughness disturbed, 6 initialised. The flag
 * bits are written with _putbit (BSET/BCLR): compiler issue 33. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_FacTqReqClu_Hys(void) __asm__("CALC_FACTQREQCLU_HYS");
void Calc_IGA_ER_Adapt(void) __asm__("CALC_IGA_ER_ADAPT");
void Lookup_Dc204_Tco(void) __asm__("LOOKUP_DC204_TCO");
void Reset_iga_er_ad_add_b4a(void) __asm__("RESET_IGA_ER_AD_ADD_B4A");
void Calc_ER_Std(void) __asm__("CALC_ER_STD");
void Reset_Dc534_d9a(void) __asm__("RESET_DC534_D9A");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define ct lv_ct
#define tco_fac  ZS_U8(lv_tco_c204)
#define std_av_lo ZS_U16(g_c534)
#define std_av    ZS_U32(g_c534)        /* er_std_av_sword_1_ : g_c534 */
#define ER_RAW  ((int *)0xC538U)        /* per segment */
#define ER_FIL  ((unsigned long *)0xC540U)
#define ER_DEV  ((int *)0xC550U)
#define ER_STD  ((int *)0xC558U)

static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

/* signed byte times a Q7 factor, saturated (a signed byte in RL4) */
static signed char mul_q7(signed char a, unsigned char f)
{
    return (signed char)Mul_S8_Q7_Sat((unsigned)(int)a, f);
}

/* bit 0 of lv_ct: fac_tq_req_clu below the idle map over n_32, with
   hysteresis; cleared in lv_lam_fd2c bit 7 */
void Calc_FacTqReqClu_Hys(void)
{
    unsigned m;

    if (TST(lv_lam_fd2c, 7)) {
        _putbit(0, ct, 0);
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__fac_tq_req_clu_is), n_32);
    m = Get_IP_Word_2D_Table(CAL_AT(ip_fac_tq_req_clu_is__n_32));
    if (m <= fac_tq_req_clu)
        _putbit(0, ct, 0);
    else if (sub_r12_r13_rets_r4(m, c_fac_tq_req_clu_is_hys) >= fac_tq_req_clu)
        _putbit(1, ct, 0);
}

/* While the roughness is measured (lv_carb_err bit 13): a correction step
   from the average deviation (every c_iga_er_ad_cor_dly calls), added to
   the adapted angle iga_er_ad_clc while the load point allows, the
   angle (temperature-weighted) within the n/load limits. Otherwise the
   applied angle fades to 0 by c_iga_er_ad_lgrd a call. */
void Calc_IGA_ER_Adapt(void)
{
    signed char a, bol, tol, lim;
    unsigned char c;

    if (!TST(lv_carb_err, 13)) {
        _putbit(0, ct, 3);
        if (iga_er_ad_add == 0) {
            iga_er_ad_cor_dly_ctr = 0;
            _putbit(0, ct, 1);
            _putbit(0, ct, 2);
        } else if ((unsigned char)(iga_er_ad_add < 0 ? -iga_er_ad_add : iga_er_ad_add) <=
                   c_iga_er_ad_lgrd) {
            iga_er_ad_add = 0;
        } else if ((signed char)c_iga_er_ad_lgrd >= iga_er_ad_add) {
            iga_er_ad_add = (signed char)(iga_er_ad_add + c_iga_er_ad_lgrd);
        } else {
            iga_er_ad_add = (signed char)(iga_er_ad_add - c_iga_er_ad_lgrd);
        }
        return;
    }
    if (!TST(ct, 3)) {
        _putbit(1, ct, 3);
        iga_er_ad_clc = iga_er_ad_mem;
    }
    if (iga_er_ad_cor_dly_ctr == 0) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_er_std_av_iga_er_cor), (unsigned)er_std_av_sword_1_ + 0x8000U);
        if (TST(lv_cdn_diag_maf_dif_ch_int, 14))
            c = (unsigned char)(Get_IP_Byte_2D_Table(CAL_AT(ip_iga_er_ad_cor_is__er_std_av)) + 0x80);
        else
            c = (unsigned char)(Get_IP_Byte_2D_Table(CAL_AT(ip_iga_er_ad_cor__er_std_av)) + 0x80);
        if (c != 0) {
            iga_er_ad_cor = (signed char)c;
            iga_er_ad_cor_dly_ctr = c_iga_er_ad_cor_dly;
        }
    } else {
        iga_er_ad_cor = 0;
        iga_er_ad_cor_dly_ctr = sub_r12_r13_rets_r4(iga_er_ad_cor_dly_ctr, c_iga_er_ad_cor_dec);
    }
    a = mul_q7(iga_er_ad_clc, tco_fac);
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_iga_er_ad), maf_word);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_n_32_iga_er_ad), n_32);
    bol = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_er_ad_bol__maf__n_32)) + 0x80);
    tol = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_er_ad_tol__maf__n_32)) + 0x80);
    if ((a <= bol && iga_er_ad_cor < 0) || (a >= tol && iga_er_ad_cor > 0)) {
        _putbit(1, ct, 2);
        _putbit(0, ct, 1);
    } else {
        _putbit(0, ct, 2);
        if (TST(lv_err_tps_det, 2) || TST(lv_cdn_diag_maf_dif_ch_int, 13) || TST(ct, 4) ||
            lamb_er_ad_mem != 0) {
            _putbit(0, ct, 1);
        } else {
            _putbit(1, ct, 1);
            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_iga_er_ad_cor_fac), maf_word);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_iga_er_ad_cor_fac), n_32);
            c = Get_IP_Byte_3D_Table(CAL_AT(ip_iga_er_ad_cor_fac__maf__n_32));
            iga_er_ad_clc = (signed char)Sat_Add_S8((unsigned)(int)iga_er_ad_clc,
                                                    (unsigned)(int)mul_q7(iga_er_ad_cor, c));
        }
    }
    lim = mul_q7(iga_er_ad_clc, tco_fac);
    iga_er_ad_lim = lim;
    if (tol < lim)
        iga_er_ad_add = tol;
    else if (bol > lim)
        iga_er_ad_add = bol;
    else
        iga_er_ad_add = lim;
}

void Lookup_Dc204_Tco(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_iga_er_ad_fac), tco);
    tco_fac = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_er_ad_fac__tco));
}

void Reset_iga_er_ad_add_b4a(void)
{
    iga_er_ad_add = 0;
    iga_er_ad_cor_dly_ctr = 0;
    _putbit(0, ct, 1);
    _putbit(0, ct, 2);
}

/* While the roughness is measured (lv_carb_err bit 13 or 14): the
   segment's roughness and derivative scaled by n^3, its filtered value,
   the deviation weighted by sign, the largest of the four segments above
   the n/load threshold (er_dif_max), filtered into the average unless the
   derivative delay or the purge diagnosis disturbs it (bits 4/5). */
void Calc_ER_Std(void)
{
    unsigned n = n_32, n3, seg;
    int d;

    if (!TST(lv_carb_err, 13) && !TST(lv_carb_err, 14)) {
        if (TST(ct, 6)) {
            _putbit(0, ct, 4);
            _putbit(0, ct, 5);
            _putbit(0, ct, 6);
            drv1_er_seg_dly_ctr = 0;
            std_av_lo = 0;
            er_std_av_sword_1_ = 0;
        }
        return;
    }
    if (!TST(ct, 6)) {
        std_av_lo = 0;
        er_std_av_sword_1_ = c_er_std_av_ini;
        _putbit(1, ct, 6);
    }
    if (n > 40) {
        n3 = Mul_Shift_U16_Sat32(n * n, n, 8);
        ER_RAW[seg_nr_er] = Mul_Shift_S16(er_av, n3, 8);
        drv1_er_stnd = Mul_Shift_S16(drv1_er, n3, 8);
    } else {
        n3 = n * n * n;
        ER_RAW[seg_nr_er] = Mul_S16_Hi(er_av, n3);
        drv1_er_stnd = Mul_S16_Hi(drv1_er, n3);
    }
    seg = seg_nr_er;
    ER_FIL[seg] = Interp_Lin_S32(ER_FIL[seg], ER_RAW[seg], (unsigned)c_er_stnd_crlc << 8);
    d = Sat_Sub_S16(ER_RAW[seg], (int)(ER_FIL[seg] >> 16));
    ER_DEV[seg] = d;
    if (d < 0)
        ER_STD[seg] = Read_MD_Signed((int)(0U - (unsigned)d), c_er_fac_neg);
    else
        ER_STD[seg] = Read_MD_Signed(d, c_er_fac_pos);
    d = er_std_0_ > er_std_1_ ? er_std_0_ : er_std_1_;
    d = d > er_std_2_ ? d : er_std_2_;
    er_std_max = d > er_std_3_ ? d : er_std_3_;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_er_std_thd), maf_word);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_er_std_thd), n_32);
    er_dif_max = Sat_Sub_S16(er_std_max, ofs(Get_IP_Word_3D_Table(CAL_AT(ip_er_std_thd__maf__n_32))));
    Get_IP_Word_Y_Axis(CAL_AT(ldp_drv1_er_stnd_ip_drv1_er_seg_dly), (unsigned)drv1_er_stnd + 0x8000U);
    n3 = Get_IP_Word_2D_Table(CAL_AT(ip_drv1_er_seg_dly__drv1_er_stnd));
    if (n3 > drv1_er_seg_dly_ctr)
        drv1_er_seg_dly_ctr = n3;
    else
        drv1_er_seg_dly_ctr = sub_r12_r13_rets_r4(drv1_er_seg_dly_ctr, c_drv1_er_seg_dly_dec);
    _putbit(drv1_er_seg_dly_ctr > 0, ct, 5);
    if (TST(ct, 5) || TST(lv_act_diagcps, 15)) {
        _putbit(1, ct, 4);
    } else {
        _putbit(0, ct, 4);
        std_av = Interp_Lin_S32(std_av, er_dif_max, (unsigned)c_er_dif_max_crlc << 8);
    }
}

void Reset_Dc534_d9a(void)
{
    std_av_lo = 0;
    er_std_av_sword_1_ = 0;
    drv1_er_seg_dly_ctr = 0;
    _putbit(0, ct, 4);
    _putbit(0, ct, 5);
}
