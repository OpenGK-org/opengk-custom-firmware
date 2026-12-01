/*
 * The air path set point: the throttle's reduced-area set point from the
 * MAF set point. Replaces ivs.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_Dc5dc_b9c(void) __asm__("RESET_DC5DC_B9C");
void Calc_AirPath_Sp(void) __asm__("CALC_AIRPATH_SP");

#define opg_mdl ZS_U16(g_c5dc)          /* the filtered opening */

#define IP_PRS_DROP     IP2D(0x45D6)    /* over maf_kgh_sp */
#define IP_OPG_BAS_ISA  IP3D(0x45E6)    /* over n_C93C, ar_red_sp_isa */
#define IP_OPG_CRLC     IP2D(0x45DE)    /* over maf_ratio_isa, byte */

void Reset_Dc5dc_b9c(void)
{
    opg_mdl = 0;
    opg_sp_mdl_isa = 0;
    prs_up_thr_ivs = 0;
}

/* The MAF set point in kg/h; the pressure upstream of the throttle (the
   ambient pressure, adapted, less the drop for that flow); the manifold
   pressure for the flow (the volumetric model), below that; the flow
   function psi of their ratio; the reduced area that passes the flow at
   it, less the adaptation, corrected; the idle actuator's share of it as
   an opening, filtered, at most opg_sp_lim_isa */
void Calc_AirPath_Sp(void)
{
    unsigned m, t;

    maf_kgh_sp = multipied_r12_r13_UGT_r14_rets_r4(maf_sp, n_C93C << 2, 0xC000);
    amp_mdl_ivs = Sat_Add_S16_v2(amp, amp_mdl_dif_i_mmv);
    prs_up_thr_ivs = sub_r12_r13_rets_r4(amp_mdl_ivs,
                                         Get_IP_Word_2D_Table_DWord_YWord(IP_PRS_DROP, maf_kgh_sp));
    m = Add_r12_r13_Return_r4(
        Div_U32_U16_Round(((unsigned long)maf_kgh_sp + eff_vol_ofs) << 11, eff_vol_slop), map_egr);
    if (m >= prs_up_thr_ivs)
        m = prs_up_thr_ivs - 1;
    map_sp = m;
    pq_sp = Div_Frac_U16_Q16(m, prs_up_thr_ivs);
    Get_Word_Y_Axis(CAL_AT(ldpm_pq_estim_id_maf_fac_ofs), pq_sp);
    t = Mul_U16_Hi(Read_Word_Far(CAL_AT(id_maf_fac_slop)), pq_sp);
    psi_sp = sub_r12_r13_rets_r4(Read_Word_Far(CAL_AT(id_maf_fac_ofs)), t);
    t = Mul_U16_Hi(Mul_U16_Hi(prs_up_thr_ivs, psi_sp), maf_mdl_con_1);
    ar_red_sp_1 = multipied_r12_r13_UGT_r14_rets_r4(maf_kgh_sp, 0x40, t);
    ar_red_sp = Div_Frac_U16_Q16(Sub_Floor0_S16(ar_red_sp_1, (unsigned)ar_red_ad_add) >> 1,
                                 (unsigned)(ar_red_ad_fac_cor >> 1) + (unsigned)(ar_red_dif_i_rel_mmv >> 1) +
                                     0x8000U);
    ar_red_sp_isa = sub_r12_r13_rets_r4(ar_red_sp, ar_red_bas_thr_ivs);
    opg_sp_mdl_bas_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_OPG_BAS_ISA, n_C93C, ar_red_sp_isa);
    maf_ratio_isa = Div_Frac_U16_Q16(maf_min_cor, maf_max_cor);
    ZS_U8(g_c21a) = Get_IP_Byte_2D_Table_DWord_YWord(IP_OPG_CRLC, maf_ratio_isa);
    opg_mdl = Interp_U16(opg_mdl, opg_sp_mdl_bas_isa, (unsigned)ZS_U8(g_c21a) << 8);
    opg_sp_mdl_isa = opg_mdl < opg_sp_lim_isa ? opg_mdl : opg_sp_lim_isa;
}
