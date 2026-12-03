/*
 * The wall-film injection correction (ti_add_wf). Per segment the film
 * masses by speed and base injection time (fast and slow film, the last
 * four in mass_*_wf_z0..z3) give their change (over one segment, or over
 * four / 4 with lc_cyl_sel_*), kept above thresholds by coolant; that
 * change, scaled by the tables for rising (lv_carb_err bit 3, with a
 * hysteresis on tib) or falling load and, in power up and its cut, split
 * between the films, feeds two first-order filters (32-bit, at
 * ti_fast_wf_acc_lo / ti_slow_wf_acc_lo); their high words above the
 * thresholds by tib add up to the correction, scaled after the start
 * (seg_ctr_wf) and, while seg_ctr_inh_wf runs, only positive. Replaces
 * wf.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_WallFilm_Seg(void) __asm__("CALC_WALLFILM_SEG");
void Reset_WallFilm_TI(void) __asm__("RESET_WALLFILM_TI");
void Init_WF_SegCtr(void) __asm__("INIT_WF_SEGCTR");
void Calc_TI_ADD_WF(void) __asm__("CALC_TI_ADD_WF");
void Calc_WallFilm_Seg_2(void) __asm__("CALC_WALLFILM_SEG_2");
void Calc_TIB(void) __asm__("CALC_TIB");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define MF ((unsigned *)mass_fast_wf_z0__addr)          /* z0..z3 */
#define MS ((unsigned *)mass_slow_wf_z0__addr)
#define ACC_F ZS_S32(ti_fast_wf_acc_lo)                 /* high word ti_fast_wf_sword_1_ */
#define ACC_S ZS_S32(ti_slow_wf_acc_lo)
#define INH ZS_U16(seg_ctr_inh_wf)

static void thresholds(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_2_wf), tco);
    ZS_U16(thd_dif_fast_wf) = Get_IP_Word_2D_Table(CAL_AT(ip_ti_dif_fast_wf_thd__tco));
    ZS_U16(thd_dif_slow_wf) = Get_IP_Word_2D_Table(CAL_AT(ip_ti_dif_slow_wf_thd__tco));
}

void Calc_WallFilm_Seg(void)
{
    INH = c_seg_ctr_inh_neg_wf;
    thresholds();
}

void Calc_WallFilm_Seg_2(void)
{
    thresholds();
}

/* all but the two post-threshold words, which the two resets differ in */
static void reset(void)
{
    unsigned i;

    ZS_U16(tib_prev_wf) = 0;
    _putbit(0, lv_carb_err, 4);
    ti_cor_slow_wf = 0;
    ti_cor_fast_wf = 0;
    ti_dif_fast_pu_wf = 0;
    ti_dif_slow_pu_wf = 0;
    ACC_F = 0;
    ACC_S = 0;
    INH = c_seg_ctr_inh_neg_wf;
    ti_add_wf = 0;
    for (i = 0; i < 4; i++) {
        MF[i] = 0;
        MS[i] = 0;
    }
}

void Reset_WallFilm_TI(void)
{
    reset();
    ti_fast_wf_post_thd = 0;
    ti_slow_wf_post_thd = 0;
}

void Init_WF_SegCtr(void)
{
    seg_ctr_wf = c_seg_ctr_wf_ini;
}

/* the film mass's change over one segment (over four, / 4, with sel) */
static int mass_dif(unsigned *z, unsigned m, unsigned char sel)
{
    int d = sel != 0 ? (int)Sat_Sub_S16_v2(m, z[3]) >> 2 : (int)Sat_Sub_S16_v2(m, z[0]);

    z[3] = z[2];
    z[2] = z[1];
    z[1] = z[0];
    z[0] = m;
    return d;
}

/* 0 below the threshold, and when negative while seg_ctr_inh_wf runs */
static int post_thd(int d, unsigned thd)
{
    unsigned a = d < 0 ? -(unsigned)d : (unsigned)d;

    if (a < thd || (d < 0 && INH != 0))
        return 0;
    return d;
}

/* the change scaled by a table's factor (x / 200H, then / 8) */
static int cor(int post, unsigned pos_off, unsigned pos_pag, unsigned is_off, unsigned is_pag)
{
    unsigned f;

    if (TST(cdn, 14) && vs == 0)
        f = Get_IP_Word_3D_Table(is_off, is_pag);
    else
        f = Get_IP_Word_3D_Table(pos_off, pos_pag);
    return MulDiv_S16_Sat(post, f, 0x200) / 8;
}

/* first-order filter: acc = acc * (1 - k) + in * 8 * k, k in 1/2^shift */
static long filter(long acc, unsigned shift, int in, unsigned char k)
{
    long a = MulDiv_S16_PSW(acc >> shift, (1U << shift) - k);
    long b = MulDiv_S16_PSW((long)((unsigned long)(long)in << 3), (unsigned)k << (16 - shift));

    return Sat_Add_S32(b, a);
}

/* the film's correction above the threshold by tib */
static int acc_thd(int hi, unsigned thd)
{
    unsigned a = hi < 0 ? -(unsigned)hi : (unsigned)hi;

    return a < thd ? 0 : hi;
}

void Calc_TI_ADD_WF(void)
{
    unsigned m, thd;
    unsigned char k, fac, kf;
    int sum;

    Calc_TIB();
    if (TST(lv_pl, 4) || TST(cdn, 11)) {
        reset();
        ti_dif_fast_wf_post_thd = 0;
        ti_dif_slow_wf_post_thd = 0;
        return;
    }

    /* rising load (bit 3) with a hysteresis on tib */
    if (TST(lv_carb_err, 4)) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_tib_1_wf), tib);
        if (!TST(lv_carb_err, 3)) {
            m = Get_IP_Word_2D_Table(CAL_AT(ip_tib_dif_pos_hys__tib));
            if (Sat_Add_U16_FFFF(ZS_U16(tib_prev_wf), m) <= tib)
                _putbit(1, lv_carb_err, 3);
        } else {
            m = Get_IP_Word_2D_Table(CAL_AT(ip_tib_dif_pos_hys__tib));
            if (Sat_Add_U16_FFFF(tib, m) <= ZS_U16(tib_prev_wf))
                _putbit(0, lv_carb_err, 3);
        }
    } else {                                    /* the first time: the masses as they are */
        _putbit(1, lv_carb_err, 4);
        _putbit(0, lv_carb_err, 3);
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_wf), n_32);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_tib_1_wf), tib);
        m = Get_IP_Word_3D_Table(CAL_AT(ip_mass_fast_wf__n__tib));
        MF[3] = MF[2] = MF[1] = MF[0] = m;
        m = Get_IP_Word_3D_Table(CAL_AT(ip_mass_slow_wf__n__tib));
        MS[3] = MS[2] = MS[1] = MS[0] = m;
    }
    ZS_U16(tib_prev_wf) = tib;

    /* the masses' changes */
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_wf), n_32);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_tib_1_wf), tib);
    m = Get_IP_Word_3D_Table(CAL_AT(ip_mass_fast_wf__n__tib));
    ZS_S16(ti_dif_fast_wf) = mass_dif(MF, m, lc_cyl_sel_fast);
    m = Get_IP_Word_3D_Table(CAL_AT(ip_mass_slow_wf__n__tib));
    ZS_S16(ti_dif_slow_wf) = mass_dif(MS, m, lc_cyl_sel_slow);
    ti_dif_fast_wf_post_thd = post_thd(ZS_S16(ti_dif_fast_wf), ZS_U16(thd_dif_fast_wf));
    ti_dif_slow_wf_post_thd = post_thd(ZS_S16(ti_dif_slow_wf), ZS_U16(thd_dif_slow_wf));

    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_1_wf), tco);
    if (TST(lv_carb_err, 3)) {
        ti_cor_fast_wf = cor(ti_dif_fast_wf_post_thd, CAL_AT(ip_ti_tco_pos_fast_wf__n__tco),
                             CAL_AT(ip_ti_tco_pos_fast_wf_is__n__tco));
        ti_cor_slow_wf = cor(ti_dif_slow_wf_post_thd, CAL_AT(ip_ti_tco_pos_slow_wf__n__tco),
                             CAL_AT(ip_ti_tco_pos_slow_wf_is__n__tco));
    } else {
        ti_cor_fast_wf = cor(ti_dif_fast_wf_post_thd, CAL_AT(ip_ti_tco_neg_fast_wf__n__tco),
                             CAL_AT(ip_ti_tco_neg_fast_wf_is__n__tco));
        ti_cor_slow_wf = cor(ti_dif_slow_wf_post_thd, CAL_AT(ip_ti_tco_neg_slow_wf__n__tco),
                             CAL_AT(ip_ti_tco_neg_slow_wf_is__n__tco));
    }

    /* power up and its cut move part of the slow film's to the fast one */
    if (TST(lv_pl, 1) || TST(lv_pl, 2)) {
        fac = TST(lv_pl, 1) ? c_fac_wf_pu : c_fac_wf_puc;
        ti_dif_slow_pu_wf = Read_MD_Signed(ti_cor_slow_wf, fac);
        ti_dif_fast_pu_wf = Sat_Add_S16(ti_cor_fast_wf, Sat_Sub_S16(ti_cor_slow_wf, ti_dif_slow_pu_wf));
    } else {
        ti_dif_slow_pu_wf = ti_cor_slow_wf;
        ti_dif_fast_pu_wf = ti_cor_fast_wf;
    }

    /* the filters */
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_1_wf), tco);
    if (TST(lv_carb_err, 3))
        kf = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_crlc_pos_fast_wf__tco));
    else
        kf = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_crlc_neg_fast_wf__tco));
    if (TST(cdn, 14))
        kf = sub_r12_13_ret_r4(kf, c_ti_crlc_fast_wf_is);
    ACC_F = filter(ACC_F, 8, ti_dif_fast_pu_wf, kf);
    if (TST(lv_carb_err, 3))
        k = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_crlc_pos_slow_wf__tco));
    else
        k = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_crlc_neg_slow_wf__tco));
    ACC_S = filter(ACC_S, 9, ti_dif_slow_pu_wf, k);

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_tib_2_wf), tib);
    thd = Get_IP_Word_2D_Table(CAL_AT(ip_ti_fast_wf_thd__tib));
    ti_fast_wf_post_thd = acc_thd(ti_fast_wf_sword_1_, thd);
    thd = Get_IP_Word_2D_Table(CAL_AT(ip_ti_slow_wf_thd__tib));
    ti_slow_wf_post_thd = acc_thd(ti_slow_wf_sword_1_, thd);

    /* the correction, scaled after the start */
    sum = Sat_Add_S16(ti_fast_wf_post_thd, ti_slow_wf_post_thd);
    if (sum > 0 && seg_ctr_wf != 0) {
        unsigned char f1, f2;

        Get_IP_Word_Y_Axis(CAL_AT(ldp_seg_ctr_fac_wf), seg_ctr_wf);
        f1 = Get_IP_Byte_2D_Table(CAL_AT(ip_seg_ctr_fac_wf__seg_ctr_wf));
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_2_wf), tco_st);
        f2 = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_tco_st_fac_wf__tco_st));
        ti_add_wf = Mul_Q15_Sat_Signed(sum, (((unsigned)f2 * f1) >> 1) + 0x8000U);
    } else {
        ti_add_wf = sum;
    }
    if (INH != 0) {
        INH--;
        if (sum < 0)
            ti_add_wf = 0;
    }
    if (seg_ctr_wf != 0)
        seg_ctr_wf--;
}
