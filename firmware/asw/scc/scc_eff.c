/*
 * Cylinder cut-off (SCC) efficiency: the base and set point, the minimum
 * ignition-efficiency torque reference, the fuel-cut release by the torque
 * requests (lv_act_aj bit 9) and the injection pattern count. Replaces
 * scc_eff.a66. The lc_ bytes are calibration switches. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/fuel/fuel.h"
#include "asw/scc/scc.h"
#include "asw/slv/slv.h"
#include "bits.h"

#define ONE 0x8000U
#define PREV ZS_U16(eff_iga_min_teg_prev)     /* eff_iga_min_teg of the last call */
#define DEC2 ZS_U16(eff_iga_min_teg_dec_2)    /* ramped down by c_min_dec_eff_iga_min_teg_2 */
#define DEC1 ZS_U16(eff_iga_min_teg_dec_1)    /* ramped down by c_min_dec_eff_iga_min_teg_1 */

void Reset_Eff_SCC(void)
{
    eff_scc_bas = ONE;
    eff_scc_sp = ONE;
    eff_scc_sp_hys = ONE;
}

void Calc_Eff_SCC_Av(void)
{
    eff_scc_av = 0;
    nr_pat_scc = 0;
    _putbit(0, lv_act_aj, 10);
    Calc_Inj_Pattern();
}

/* a total fuel cut requested by one of the enabled sources */
static int fcut_total(void)
{
    return (TST(lv_asr_req, 5) && lc_ena_fcut_tot_gs != 0 && TST(lv_lam_fd2c, 13)) ||
           (TST(lv_asr_act, 7) && lc_ena_fcut_tot_asr != 0) ||
           (TST(lv_fcut_fast, 0) && lc_ena_fcut_tot_fast != 0) ||
           (TST(lv_fcut_fast, 1) && lc_ena_fcut_tot_tra != 0) ||
           (TST(lv_act_cle_slv_ivvt, 2) && lc_ena_fcut_tot_n_max != 0);
}

/* the cut-off released (lv_act_aj bit 9) */
static int scc_release(void)
{
    if (lc_tq_scc_ena_man != 0 || TST(lv_ast, 7))
        return 1;
    if (!TST(lv_ast, 8) && lc_tq_scc_inh_man == 0 && TST(lv_ast, 9))
        return 1;
    if ((TST(lv_asr_act, 7) && lc_inh_fcut_asr == 0) ||
        (TST(lv_act_cle_slv_ivvt, 2) && lc_inh_fcut_n_max == 0) ||
        (TST(lv_fcut_fast, 0) && lc_inh_fcut_fast == 0) ||
        (TST(lv_fcut_fast, 1) && lc_inh_fcut_tra == 0))
        return 1;
    if (!TST(lv_asr_req, 5) || lc_inh_fcut_gs != 0)
        return 0;
    return !TST(lv_lam_fd2c, 9) || lc_inh_fcut_gs_iga != 0;
}

void Calc_Eff_SCC_Pattern(void)
{
    unsigned e;

    Calc_Fcut_Fast();
    if (lc_ena_eff_scc_bas_man != 0)
        eff_scc_bas = c_eff_scc_bas_man;
    else if (TST(lv_lam_fd2c, 14))
        eff_scc_bas = ZS_U16(eff_scc_bas_ext);
    else
        eff_scc_bas = ONE;
    fac_iga_min_teg_iga_bas = eff_scc_bas < ONE || fcut_total() ? ONE : c_fac_iga_min_teg_iga_bas;
    _putbit(scc_release(), lv_act_aj, 9);

    /* the minimum-efficiency target falls by two ramps */
    if (PREV < eff_iga_min_teg) {
        e = eff_iga_min_teg;
    } else {
        DEC1 = Ramp_Down_U16(eff_iga_min_teg, DEC1, c_min_dec_eff_iga_min_teg_1);
        e = Sat_Sub_U16(DEC1, eff_iga_min_teg) < c_hys_eff_iga_min_teg ? DEC1 : eff_iga_min_teg;
    }
    DEC2 = Ramp_Down_U16(e, DEC2, c_min_dec_eff_iga_min_teg_2);
    PREV = eff_iga_min_teg;
    e = Mul_Q15_Sat(Sat_Sub_U16(ONE, fac_iga_min_teg_iga_bas), DEC2);
    eff_iga_min_scc = Sat_Add_U16_FFFF(Mul_Q15_Sat(eff_iga_bas_cor, fac_iga_min_teg_iga_bas), e);
    tqi_ref_iga_min_scc = Mul_Q15_Sat_Signed(
        tqi_ref, Mul_Q15_Sat(eff_lamb_bas_cor, Mul_Q15_Sat(eff_egr_hom, eff_iga_min_scc)));

    if (lc_eff_scc_sp_man != 0)
        eff_scc_sp = c_eff_scc_sp_man;
    else if (TST(lv_act_aj, 9) && tqi_ref_iga_min_scc > tqi_req_fast)
        eff_scc_sp = Div_Frac_U16_Q16((unsigned)tqi_req_fast, (unsigned)tqi_ref_iga_min_scc) >> 1;
    else
        eff_scc_sp = ONE;

    if (Sat_Sub_U16(eff_scc_sp, eff_scc_sp_hys) > c_eff_scc_sp_hys ||
        ONE - c_eff_scc_sp_hys <= eff_scc_sp || eff_scc_sp < eff_scc_sp_hys)
        eff_scc_sp_hys = eff_scc_sp;
    nr_pat_scc = (unsigned char)Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_nr_pat_scc__near), eff_scc_sp_hys);
    Calc_Inj_Pattern();
}
