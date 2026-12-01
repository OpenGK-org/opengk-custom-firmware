/*
 * The reduced-area and MAF availability limits for the ambient pressure
 * acquisition. Replaces avl.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"

void Calc_AR_Red_Avl(void) __asm__("CALC_AR_RED_AVL");
void Reset_uVar1_89c(void) __asm__("RESET_UVAR1_89C");

#define IP_AR_RED_MAX_ISA IP3D(0x47E8)   /* over FFFFh, n_C93C */
#define IP_PQ_AVL         IP3D(0x47DC)   /* over a factor, fac_2_pq */

/* the MAF for p less the volumetric offset (not below 0): * C000H / (4 *
   speed), rounded */
static unsigned maf_of(unsigned p)
{
    return multipied_r12_r13_UGT_r14_rets_r4(sub_r12_r13_rets_r4(p, eff_vol_ofs), 0xC000, n_C93C << 2);
}

/* the same for r * x >> 16 */
static unsigned maf_for(unsigned r, unsigned x)
{
    return maf_of(Mul_U16_Hi(r, x));
}

/* the reduced area limits from the base threshold (scaled by the
   adaptation and its I part, halved, saturated); the pressure ratio
   factors and their limits; the MAF limits and the MAF's share of the
   maximum */
void Calc_AR_Red_Avl(void)
{
    unsigned f, r;
    unsigned long slop7 = (unsigned long)eff_vol_slop << 7;

    ar_red_max_avl_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_AR_RED_MAX_ISA, 0xFFFF, n_C93C);
    f = Sat_Add_S16_v2(0x8000, ar_red_ad_fac_cor >> 1);
    f = Sat_Add_S16_v2(f, ar_red_dif_i_rel_mmv >> 1);
    ar_red_min_avl = Sat_Add_S16_v2(Mul_Q15_Sat(ar_red_bas_thr_ivs, f), ar_red_ad_add);
    ar_red_max_avl = Sat_Add_S16_v2(Mul_Q15_Sat(Add_r12_r13_Return_r4(ar_red_bas_thr_ivs, ar_red_max_avl_isa), f),
                                    ar_red_ad_add);
    fac_1_pq_min = MulDiv_U16(maf_mdl_con_1, ar_red_min_avl, (unsigned)slop7, (unsigned)(slop7 >> 16));
    fac_1_pq_max = MulDiv_U16(maf_mdl_con_1, ar_red_max_avl, (unsigned)slop7, (unsigned)(slop7 >> 16));
    r = multipied_r12_r13_UGT_r14_rets_r4(eff_vol_slop, prs_up_thr_ivs, 0x800);
    fac_2_pq = Div_Frac_U16_Q16(eff_vol_ofs, r);
    pq_min_avl = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_PQ_AVL, fac_1_pq_min, fac_2_pq);
    pq_max_avl = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_PQ_AVL, fac_1_pq_max, fac_2_pq);
    maf_min_cor = maf_for(r, pq_min_avl);
    maf_max_cor = maf_for(r, pq_max_avl);
    fac_maf_max = Div_Frac_U16_Q16(maf_word >> 1, maf_max_cor);
}

/* the total MAF maximum for the maximum pressure */
void Reset_uVar1_89c(void)
{
    maf_max_tot = maf_of(multipied_r12_r13_UGT_r14_rets_r4(prs_up_thr_max, eff_vol_slop, 0x800));
}
