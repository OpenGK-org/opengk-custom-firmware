/*
 * The indicated torque set point (with the torque-intervention decision),
 * the actual engine torque and the reference/base torques. Replaces
 * tqi_tqe.a66.
 *
 * lv_act_cle_slv_ivvt bit 10: the set point differs from the base by more
 * than the calibrated band (hysteresis); bit 11: the ignition takes the
 * fast set point. The flag bits are written with _putbit (BSET/BCLR):
 * compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TQI_Sp(void) __asm__("CALC_TQI_SP");
void Calc_TQE(void) __asm__("CALC_TQE");
void Set_eff_tot_bas_21e(void) __asm__("SET_EFF_TOT_BAS_21E");
void Calc_TQI_Ref_Bas(void) __asm__("CALC_TQI_REF_BAS");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define act lv_act_cle_slv_ivvt
#define IP_MAF_SP_TQI IP3D(0x463A)     /* over n_32, tqi_sp_maf */
#define IP_TQI_REF    IP3D(0x4646)     /* over n_32, maf_word */

static int max0(int a)
{
    return a > 0 ? a : 0;
}

/* bit 10 of lv_act_cle_slv_ivvt: d outside lo..hi; it stays set inside
   while d is within the hysteresis of either edge */
static void band(int d, int lo, int hi, int hys_lo, int hys_hi)
{
    if (d < lo || d > hi)
        _putbit(1, act, 10);
    else if (!(TST(act, 10) && (d < Sat_Add_S16(lo, hys_lo) || d > Sat_Sub_S16(hi, hys_hi))))
        _putbit(0, act, 10);
}

/* The fast set point tqi_sp_1 against the base corrected by the reserve:
   a difference outside the band (the idle band under condition bit 14)
   with the ASR bit 5, or the calibrated enable, lets the ignition take
   tqi_sp_1 (unless inhibited). The air path gets the slow set point
   through the base efficiency. */
void Calc_TQI_Sp(void)
{
    int d;

    if (!TST(lv_ast, 6))
        return;
    tqi_bas_cor_ch = Sat_Sub_S16(tqi_bas, tq_add_req_act_fil_ch);
    tqi_fast = tqi_req_fast >= tqi_bas_cor_ch ? tqi_bas_cor_ch : tqi_req_fast;
    tqi_sp_1 = max0(Sat_Add_S16(Sat_Add_S16(tqi_fast, tq_dif_p_d_fast_is), tq_dif_aj));
    if (tqi_add_act > 0)
        tqi_bas_cor = MulDiv_S16_c((int)tqi_req_tra, (unsigned)tqi_bas, tqi_add_act);
    else
        tqi_bas_cor = 0;
    d = Sat_Sub_S16(tqi_sp_1, tqi_bas_cor);
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14))
        band(d, c_tq_dif_is_1, c_tq_dif_is_2, c_tq_dif_hys_is_1, c_tq_dif_hys_is_2);
    else
        band(d, c_tq_dif_1, c_tq_dif_2, c_tq_dif_hys_1, c_tq_dif_hys_2);
    _putbit(((TST(act, 10) && TST(lv_asr_act, 5)) || lc_tq_intv_ena_as != 0) &&
            lc_tq_intv_inh_as == 0, act, 11);
    tqi_sp_2 = TST(act, 12) ? (int)tqi_req_tra : tqi_bas_cor;
    tqi_sp_3 = TST(act, 11) ? tqi_sp_1 : tqi_sp_2;
    tqi_sp = lc_tqi_sp_man_act != 0 ? c_tqi_sp_man : tqi_sp_3;
    if (lc_tqi_sp_man_act != 0)
        tqi_sp_maf_1 = c_tqi_sp_man;
    else
        tqi_sp_maf_1 = max0(Sat_Add_S16(tqi_req_slow, tq_dif_p_d_slow_is));
    tqi_sp_maf_2 = Div_Q16_Round(tqi_sp_maf_1 >> 1, eff_tot_bas_slow);
    tqi_sp_maf = tqi_min_pu > tqi_sp_maf_2 ? tqi_min_pu : tqi_sp_maf_2;
    maf_sp_tqi = Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_MAF_SP_TQI, n_32,
                                                        (unsigned)tqi_sp_maf);
}

/* the engine torque from the reference and the actual efficiencies; at
   the clutch less the losses and the speed gradient's inertia tqe_dif
   (n_grd * c_fac_tqe, the low word of the product) */
void Calc_TQE(void)
{
    if (TST(lv_ast, 6)) {
        eff_tot_av = Mul_Q15_Sat(Mul_Q15_Sat(eff_iga_av, eff_scc_av), eff_lamb_av);
        tqi_av_hom = max0(Mul_Q15_Sat_Signed(tqi_ref, eff_tot_av));
    } else {
        tqi_av_hom = 0;
    }
    tqi_av = tqi_av_hom;
    tq_av = Sat_Add_S16(tqi_av, tq_loss);
    tqe_dif = (int)((unsigned)(int)n_grd * c_fac_tqe);
    tqe = Sat_Sub_S16(tq_av, tqe_dif);
}

void Set_eff_tot_bas_21e(void)
{
    eff_tot_bas = 0x8000;
}

/* the reference torque over n_32 and the air mass, and its products with
   the base efficiencies */
void Calc_TQI_Ref_Bas(void)
{
    unsigned e;

    if (!TST(lv_ast, 6))
        return;
    tqi_ref = (int)Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_TQI_REF, n_32, maf_word);
    tqi_ref_lamb = Mul_Q15_Sat_Signed(tqi_ref, eff_lamb_bas_cor);
    tqi_ref_lamb_scc = Mul_Q15_Sat_Signed(tqi_ref_lamb, eff_scc_bas);
    tqi_ref_iga = Mul_Q15_Sat_Signed(tqi_ref, eff_iga_bas_cor);
    tqi_ref_iga_scc = Mul_Q15_Sat_Signed(tqi_ref_iga, eff_scc_bas);
    if (lc_mod_eff_av != 0)
        tqi_bas = Mul_Q15_Sat_Signed(tqi_ref_iga, Mul_Q15_Sat(Mul_Q15_Sat(eff_scc_av, eff_lamb_av),
                                                              eff_egr_hom));
    else
        tqi_bas = Mul_Q15_Sat_Signed(tqi_ref_iga_scc, Mul_Q15_Sat(eff_lamb_sp_bas, eff_egr_hom));
    tqi_ref_iga_lamb = Mul_Q15_Sat_Signed(tqi_ref_iga, eff_lamb_bas_cor);
    tqi_ref_scc = Mul_Q15_Sat_Signed(tqi_ref, eff_scc_bas);
    tqi_ref_iga_min_lamb = Mul_Q15_Sat_Signed(tqi_ref_lamb, eff_iga_min);
    e = Mul_Q15_Sat(Mul_Q15_Sat(eff_lamb_bas_cor, eff_scc_bas), eff_egr_hom);
    eff_tot_bas = Mul_Q15_Sat(eff_iga_bas_cor, e);
    eff_tot_bas_slow = Mul_Q15_Sat(eff_iga_bas_cor_knk_fil, e);
}
