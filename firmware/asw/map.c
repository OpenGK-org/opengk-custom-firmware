/*
 * The intake manifold model: the manifold pressure from the throttle and
 * EGR flows against the cylinder flow (Acq_AMP_Mes), and the air charge
 * with its prediction (Calc_AirCharge_Model). Replaces map.a66.
 *
 * Both functions are near: maf_variables.a66 calls them with CALLA.
 * Words wrap as in the assembly (unsigned arithmetic). The model ends with
 * the custom boost estimate (custom/boost_estimate.c). Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near Acq_AMP_Mes(void) __asm__("ACQ_AMP_MES");
void _near Calc_AirCharge_Model(void) __asm__("CALC_AIRCHARGE_MODEL");
void OGK_EstimateBoost(void) __asm__("OGK_ESTIMATEBOOST");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define thr_con  ZS_U16(g_cc6e)        /* the throttle's flow constant */
#define egr_con  ZS_U16(g_cc70)        /* the EGR valve's */
#define seg_con  ZS_U16(g_cc6c)        /* the segment time's */
#define drv1_z   ZS_S16(lv_maf_cc6a)   /* map_drv1 of the last call */

/* The steady-state manifold pressure where the throttle and EGR flows
   (linear in the pressure ratio) meet the cylinder flow, from the last
   pressure and its derivative over a segment: one scaling while the
   coefficients fit (the sum of the slopes below FFFFh, the offsets
   without a carry), a coarser one otherwise. Near the upstream pressure
   (pq above c_pq_thd, unless lv_pl bit 4) the static solution; below the
   upstream pressure in any case. Then pq and pq_egr. */
void _near Acq_AMP_Mes(void)
{
    unsigned o_thr, o_egr, s_egr, slop, half, d, num, p;

    thr_con = Mul_U16_Hi(ar_red, maf_mdl_con_1);
    o_thr = Mul_Shift_U16_Sat(thr_con, maf_fac_ofs, 11);
    egr_con = Mul_U16_Hi(0, ZS_U16(lv_maf_cc36));
    o_egr = Mul_Shift_U16_Sat(egr_con, maf_fac_ofs_egr, 11);
    s_egr = Mul_Shift_U16_Sat(egr_con, maf_fac_slop_egr, 11);
    slop = Sat_Add3_U16(Mul_Shift_U16_Sat(thr_con, maf_fac_slop, 11), s_egr, eff_vol_slop);
    seg_con = Mul_Shift_U16_Sat(t_seg_av, maf_mdl_con_0, 11);
    half = seg_con >> 1;
    slop++;
    if (slop != 0 && (unsigned)~o_egr >= o_thr) {
        o_thr = Mul_Shift_U16_Sat(o_thr, prs_up_thr, 15);
        num = Sat_Add3_U16(Mul_Shift_U16_Sat(o_egr, prs_ex, 15), o_thr, eff_vol_ofs >> 4);
        d = Mul_U16_Hi(half, slop) + 0x800;
        p = multipied_r12_r13_UGT_r14_rets_r4(num, half, d) >> 1;
        p = Sat_Add_S16_v2(p, MulDiv_Round_S16(
            0x801, (int)Sat_Add_U16(map, (unsigned)Mul_Shift_S16(map_drv1, t_seg_av, 14)), d));
        if (p >= Mul_U16_Hi(c_pq_thd, prs_up_thr) && !TST(lv_pl, 4))
            p = Div_Frac_U16_Q16(num, slop) >> 1;
    } else {
        slop = Sat_Add3_U16(Mul_U16_Hi(thr_con, maf_fac_slop), Mul_U16_Hi(egr_con, maf_fac_slop_egr),
                            eff_vol_slop >> 5);
        o_thr = Mul_Shift_U16_Sat(prs_up_thr, Mul_U16_Hi(thr_con, maf_fac_ofs), 14);
        num = Sat_Add3_U16(Mul_Shift_U16_Sat(prs_ex, Mul_U16_Hi(egr_con, maf_fac_ofs_egr), 14),
                           o_thr, eff_vol_ofs >> 8);
        d = Mul_Shift_U16_Sat(half, slop, 13) + 0x200;
        p = multipied_r12_r13_UGT_r14_rets_r4(num, half << 1, d);
        p = Sat_Add_S16_v2(p, MulDiv_Round_S16(
            0x200, (int)Sat_Add_U16(map, (unsigned)Mul_Shift_S16(map_drv1, t_seg_av, 14)), d));
        if (p >= Mul_U16_Hi(c_pq_thd, prs_up_thr) && !TST(lv_pl, 4))
            p = multipied_r12_r13_UGT_r14_rets_r4(num, 0x4001, slop);
    }
    d = prs_up_thr;
    if (p >= d)
        p = d - 1;
    map = p;
    pq = Div_Frac_U16_Q16(p, d);
    pq_egr = Div_Frac_U16_Q16(p, prs_ex);
}

/* the cylinder flow per stroke at map */
static unsigned per_stroke(unsigned m)
{
    return multipied_r12_r13_UGT_r14_rets_r4(m, 0xC000, n_C93C << 2);
}

/* The cylinder, EGR and throttle flows at the modelled pressure, the
   pressure derivative, the EGR partial pressure and the fresh-gas
   charge; the pressures and flows one segment ahead. */
void _near Calc_AirCharge_Model(void)
{
    unsigned t, f;
    int e;

    maf_cyl = sub_r12_r13_rets_r4(Mul_Shift_U16_Sat(map, eff_vol_slop, 11), eff_vol_ofs);
    maf_cyl_stk = per_stroke(maf_cyl);
    t = sub_r12_r13_rets_r4(maf_fac_ofs_egr, Mul_U16_Hi(maf_fac_slop_egr, pq_egr));
    maf_egr = Mul_Shift_U16_Sat(Mul_Shift_U16_Sat(egr_con, t, 11), prs_ex, 11);
    egr_ratio = Div_Frac_U16_Q16(maf_egr, maf_cyl);
    drv1_z = map_drv1;
    if (pq <= c_pq_thd) {
        t = sub_r12_r13_rets_r4(maf_fac_ofs, Mul_U16_Hi(maf_fac_slop, pq));
        maf_thr = Mul_Shift_U16_Sat(Mul_Shift_U16_Sat(thr_con, t, 11), prs_up_thr, 11);
        map_drv1 = Mul_Shift_S16((int)(maf_thr - maf_cyl + maf_egr), maf_mdl_con_0, 14);
    } else {
        maf_thr = sub_r12_r13_rets_r4(maf_cyl, maf_egr);
        map_drv1 = 0;
    }
    t = Mul_U16_Hi(eff_vol_slop, seg_con) + 0x800;
    map_egr = multipied_r12_r13_UGT_r14_rets_r4(Mul_U16_Hi(seg_con, maf_egr) + map_egr, 0x801, t);
    map_fg = map - map_egr;
    if (pq <= c_pq_thd)
        e = Mul_S16_Hi((int)((maf_egr - Mul_Shift_U16_Sat(map_egr, eff_vol_slop, 11)) << 1),
                       maf_mdl_con_0 << 1);
    else
        e = 0;
    maf_fg_cyl = sub_r12_r13_rets_r4(Mul_Shift_U16_Sat32(eff_vol_slop, map_fg, 11), eff_vol_ofs);
    maf_fg_cyl_stk = per_stroke(maf_fg_cyl);
    f = Mul_Frac_U16_Sat(t_seg_av, (unsigned)ZS_U8(g_c322) << 5);
    map_egr_pred = (unsigned)Mul_S16_Hi((int)((unsigned)map_egr_drv1 + (unsigned)e), f) + map_egr;
    map_egr_drv1 = e;
    t = Sat_Add_S16_v2(map, Mul_S16_Hi(Sat_Add_S16(map_drv1, drv1_z), f));
    if (t > prs_up_thr)
        t = prs_up_thr - 1;
    map_pred = t;
    map_fg_pred = t - map_egr_pred;
    maf_pred_kgh = Mul_Shift_S16(Sat_Add_S16(map_drv1, drv1_z), Mul_U16_Hi(eff_vol_slop, f), 11);
    maf_pred = MulDiv_Round_S16(0xC000, maf_pred_kgh, n_C93C << 2);
    OGK_EstimateBoost();
}
