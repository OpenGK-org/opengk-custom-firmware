/*
 * The air path set point: the throttle's reduced-area set point from the
 * MAF set point. Replaces ivs.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"

#define opg_mdl ZS_U16(opg_mdl_ivs)          /* the filtered opening */

#define IP_PRS_DROP     IP2D(ip2d_amp_dec__near)    /* over maf_kgh_sp */
#define IP_OPG_BAS_ISA  IP3D(ip3d_opg_sp_mdl_bas_isa__near)    /* over n_eng, ar_red_sp_isa */
#define IP_OPG_CRLC     IP2D(ip2d_crlc_opg_sp_mdl_isa__near)    /* over maf_ratio_isa, byte */

void Reset_IVS_Mdl(void)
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

    maf_kgh_sp = MulDiv_U16_Round_Sat(maf_sp, n_eng << 2, 0xC000);
    amp_mdl_ivs = Sat_Add_S16_v2(amp, amp_mdl_dif_i_mmv);
    prs_up_thr_ivs = Sat_Sub_U16(amp_mdl_ivs,
                                         Get_IP_Word_2D_Table_DWord_YWord(IP_PRS_DROP, maf_kgh_sp));
    m = Sat_Add_U16_FFFF(
        Div_U32_U16_Round(((unsigned long)maf_kgh_sp + eff_vol_ofs) << 11, eff_vol_slop), map_egr);
    if (m >= prs_up_thr_ivs)
        m = prs_up_thr_ivs - 1;
    map_sp = m;
    pq_sp = Div_Frac_U16_Q16(m, prs_up_thr_ivs);
    Get_Word_Y_Axis(CAL_AT(ldpm_pq_estim_id_maf_fac_ofs), pq_sp);
    t = Mul_U16_Hi(Read_Word_Far(CAL_AT(id_maf_fac_slop)), pq_sp);
    psi_sp = Sat_Sub_U16(Read_Word_Far(CAL_AT(id_maf_fac_ofs)), t);
    t = Mul_U16_Hi(Mul_U16_Hi(prs_up_thr_ivs, psi_sp), maf_mdl_con_1);
    ar_red_sp_1 = MulDiv_U16_Round_Sat(maf_kgh_sp, 0x40, t);
    ar_red_sp = Div_Frac_U16_Q16(Sub_Floor0_S16(ar_red_sp_1, (unsigned)ar_red_ad_add) >> 1,
                                 (unsigned)(ar_red_ad_fac_cor >> 1) + (unsigned)(ar_red_dif_i_rel_mmv >> 1) +
                                     0x8000U);
    ar_red_sp_isa = Sat_Sub_U16(ar_red_sp, ar_red_bas_thr_ivs);
    opg_sp_mdl_bas_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_OPG_BAS_ISA, n_eng, ar_red_sp_isa);
    maf_ratio_isa = Div_Frac_U16_Q16(maf_min_cor, maf_max_cor);
    ZS_U8(crlc_opg_sp_mdl_isa) = Get_IP_Byte_2D_Table_DWord_YWord(IP_OPG_CRLC, maf_ratio_isa);
    opg_mdl = Interp_U16(opg_mdl, opg_sp_mdl_bas_isa, (unsigned)ZS_U8(crlc_opg_sp_mdl_isa) << 8);
    opg_sp_mdl_isa = opg_mdl < opg_sp_lim_isa ? opg_mdl : opg_sp_lim_isa;
}
