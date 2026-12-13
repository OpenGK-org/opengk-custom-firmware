/*
 * The exhaust gas temperature model (static temperature from the load,
 * lambda and the efficiency loss, filtered up/down to the catalyst inlet
 * and outlet temperatures) and the cold-start air mass integral.
 * Replaces teg_cold.a66.
 *
 * lv_maf_puls bits: 13/14 the integrated air mass passed its minimum for
 * the inlet/outlet model (cold start done), 15 the catalyst too hot for
 * fuel cut (hysteresis). Temperatures are words limited to 7FF0h. The
 * flag bits are written with _putbit (BSET/BCLR). Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/teg/teg.h"
#include "bits.h"

void Set_ctr_cold_st(void) __asm__("SET_CTR_COLD_ST");
      /* mpl.c */

#define puls lv_maf_puls
#define vs5 TST(lv_cdn_diag_vs_plaus, 5)
#define fac_tmp ZS_U8(teg_fac_tmp)
#define TEG_MAX 0x7FF0U

#define IP_INT_TEG      IP3D(ip3d_int_teg__near)    /* over eff_iga_av, maf_kgh */
#define IP_INT_MIN      IP3D(ip3d_int_teg_thd__near)    /* over tco_st, tia */
#define IP_FAC_COLD     IP2D(ip2d_ctr_cold_st__near)    /* over ctr_cold_st */
#define IP_TEG_BAS      IP3D(ip3d_ipm_teg_1__near)    /* over n_32, load */
#define IP_TEG_POW      IP2D(ip2d_ipm_add_teg_iga__near)    /* over the power loss */
#define IP_TEG_LAMB     IP2D(ip2d_fac_lamb_teg__near)    /* over lambda */
#define IP_FAC_SCC      IP2D(ip2d_fac_scc_teg__near)    /* over nr_pat_scc_teg_1 */
#define IP_TEG_TCO      IP2D(ip2d_add_teg_stat_scc__near)    /* over maf_kgh */
#define IP_FAC_VS       IP2D(ip2d_fac_vs_teg_1__near)    /* over vs */
#define IP_CRLC_UP_INC  IP2D(ip2d_crlc_teg_inc_1__near)
#define IP_CRLC_UP_DEC  IP2D(ip2d_crlc_teg_dec_1__near)
#define IP_SUBT_ST      IP2D(ip2d_teg_subt_st__near)    /* over tco_st */
#define IP_SUBT_DEC     IP2D(ip2d_dec_teg_subt__near)
#define IP_INT_DOWN_MIN IP3D(ip3d_int_teg_cat_down_thd__near)    /* over tco_st, tia */
#define IP_EXO          IP3D(ip3d_add_teg_exo__near)    /* over lambda, maf_kgh */
#define IP_CRLC_DN_INC  IP2D(ip2d_crlc_teg_down_inc_1__near)
#define IP_CRLC_DN_DEC  IP2D(ip2d_crlc_teg_down_dec_1__near)
#define IP_DOWN_SUBT_ST IP2D(ip2d_teg_down_subt_st__near)    /* over tco_st */
#define IP_DOWN_SUBT_DEC IP2D(ip2d_dec_teg_down_subt__near)
#define IP_TEG_S        IP3D(ip3d_teg_s_1__near)    /* over teg_load_idx, n_32 */
#define IP_CRLC_UP_INC_S IP2D(ip2d_crlc_teg_inc_s_1__near)
#define IP_CRLC_UP_DEC_S IP2D(ip2d_crlc_teg_dec_s_1__near)
#define IP_EXO_S        IP3D(ip3d_add_teg_exo_s__near)    /* over teg_load_idx, n_32 */

void Set_ctr_cold_st(void)
{
    ctr_cold_st = 0;
}

void Reset_ctr_cold_st_3c2(void)
{
    ctr_cold_st++;
    teg_subt_st = Get_IP_Word_2D_Table_DWord_YByte(IP_SUBT_ST, tco_st);
    teg_down_subt_st = 0;
}

void Reset_TEG_Mdl(void)
{
    int_teg_maf = 0;
    _putbit(0, puls, 15);
    _putbit(0, puls, 14);
    _putbit(0, puls, 13);
    teg_cat_up_mdl_1 = 0;
    teg_cat_down_mdl_1 = 0;
}

static unsigned lim(unsigned v)
{
    return v > TEG_MAX ? TEG_MAX : v;
}

/* the power the ignition efficiency loses (a - b of the reference torque
   t), per time at n_32: 0 when negative, at most FD03h */
static unsigned pow_dif(unsigned a, unsigned b, int t)
{
    unsigned p = (unsigned)Mul_S16_Q15_Round((int)Sat_Sub_S16_v2(a, b), t);

    if (p >= 0x8000U)
        return 0;
    p = Mul_Frac_U16_Sat(p, (unsigned)n_32 << 2);
    return p >= 0xFD03U ? 0xFD03U : p;
}

/* the static temperature at the load: the base map plus the power-loss
   map, scaled by the speed factor and the lambda map */
static unsigned teg_stat(unsigned load, unsigned pow, unsigned lamb)
{
    unsigned t = Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TEG_BAS, n_32, load);

    t = lim(t + Get_IP_Word_2D_Table_DWord_YWord(IP_TEG_POW, pow));
    t = Mul_Frac_U16_Sat(t, (unsigned)Get_IP_Byte_2D_Table_DWord_YByte(IP_FAC_VS, vs) << 2);
    return Mul_Shift_U16_Sat32(t, Get_IP_Word_2D_Table_DWord_YWord(IP_TEG_LAMB, lamb), 14);
}

/* the filter coefficient: rising, or (falling) the post-start ones */
static unsigned crlc(int rising, const struct ip2d *inc, const struct ip2d *dec, unsigned puc,
                     unsigned pu)
{
    if (rising)
        return Get_Word_2D_Table_DWord_YWord(inc, maf_kgh);
    if (TST(lv_pl, 1) || TST(lv_pl, 2))
        return TST(lv_pl, 2) ? puc : pu;
    return Get_Word_2D_Table_DWord_YWord(dec, maf_kgh);
}

/* the cold-start integral and its two thresholds */
static void cold_start(void)
{
    unsigned m;

    if (!TST(lv_pl, 2)) {
        fac_int_teg_maf_sa = ZS_U8(lv_teg_coldst) == 0 ? c_fac_int_teg_maf_sa : 0x40;
        m = (unsigned)Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP_INT_TEG, eff_iga_av, maf_kgh) *
            fac_int_teg_maf_sa;
        int_teg_maf = Sat_Add_U16_FFFF(int_teg_maf, Mul_Shift_U16_Sat32(m, maf_kgh, 14));
    }
    fac_tmp = (unsigned char)Get_Byte_2D_Table_DWord_YByte(IP_FAC_COLD, ctr_cold_st);
    if (!TST(puls, 13) &&
        Mul_Shift_U16_Sat32(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_INT_MIN, tco_st, tia),
                            (unsigned)fac_tmp * fac_teg_min_cor, 10) <= int_teg_maf)
        _putbit(1, puls, 13);
    if (!TST(puls, 14) &&
        Mul_Shift_U16_Sat32(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_INT_DOWN_MIN, tco_st, tia),
                            (unsigned)fac_tmp * fac_teg_cat_down_min_cor, 10) <= int_teg_maf) {
        _putbit(1, puls, 14);
        teg_down_subt_st = Get_IP_Word_2D_Table_DWord_YByte(IP_DOWN_SUBT_ST, tco_st);
    }
    if (TST(puls, 13) && TST(puls, 14))
        ctr_cold_st = 0;
}

/* The static exhaust temperature (homogeneous: the load/lambda maps and
   the efficiency loss, the stratified-charge share and the coolant;
   otherwise the stratified map), the catalyst inlet temperature filtered
   toward it less the start offset, the outlet one with the exotherm, the
   fuel-cut inhibit, and the maximum static temperature. */
void Calc_TEG_Model(void)
{
    unsigned t, c, f;

    if (!TST(lv_pl, 9) || TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    if (!(TST(puls, 13) && TST(puls, 14)))
        cold_start();

    if (vs5) {
        pow_dif_1 = pow_dif(eff_iga_bas, eff_iga_av_cbk_1, tqi_ref);
        t = teg_stat(ZS_U8(maf_word_byte_1_), pow_dif_1, ZS_U16(lamb_sp_z));
        fac_tmp = (unsigned char)Get_Byte_2D_Table_DWord_YByte(IP_FAC_SCC, nr_pat_scc_teg_1);
        t = Mul_U16_Hi(t, (unsigned char)(0xC0 - fac_tmp) * 0x155U);
        c = tco + Get_IP_Word_2D_Table_DWord_YWord(IP_TEG_TCO, maf_kgh);
        if (c < 0x40)
            c = 0x40;
        c = Mul_Frac_U16_Sat(c - 0x40, (unsigned)fac_tmp << 4);
        t = lim(Sat_Add_S16_v2(t + c, add_teg_cor));
        teg_stat_hom_1 = t;
        teg_stat_1 = t;
    } else {
        f = (unsigned)Get_IP_Byte_2D_Table_DWord_YByte(IP_FAC_VS, vs) << 2;
        t = Mul_Frac_U16_Sat(Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_TEG_S, ZS_U16(teg_load_idx),
                                                                     n_32), f);
        t = lim(Sat_Add_S16_v2(t, add_teg_cor));
        teg_stat_s_1 = t;
        teg_stat_1 = t;
    }

    /* the catalyst inlet */
    c = crlc(teg_stat_1 >= teg_cat_up_mdl_1, vs5 ? IP_CRLC_UP_INC : IP_CRLC_UP_INC_S,
             vs5 ? IP_CRLC_UP_DEC : IP_CRLC_UP_DEC_S, c_crlc_teg_dec_puc, c_crlc_teg_dec_pu);
    if (teg_subt_st == 0) {
        t = teg_stat_1;
    } else {
        teg_subt_st = Sat_Sub_U16(teg_subt_st,
                                          Get_IP_Word_2D_Table_DWord_YWord(IP_SUBT_DEC, maf_kgh));
        t = Sat_Sub_U16(teg_stat_1, teg_subt_st);
    }
    teg_cat_up_mdl_1 = Interp_U16(teg_cat_up_mdl_1, t, c);

    /* the catalyst outlet */
    if (TST(puls, 14)) {
        if (vs5)
            add_teg_exo_1 = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_EXO, ZS_U16(lamb_sp_z), maf_kgh);
        else
            add_teg_exo_1 = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_EXO_S, ZS_U16(teg_load_idx),
                                                                  n_32);
        teg_cat_down_stat_1 = lim(teg_cat_up_mdl_1 + add_teg_exo_1);
    } else {
        teg_cat_down_stat_1 = c_teg_stat_min;
    }
    c = crlc(teg_cat_down_stat_1 >= teg_cat_down_mdl_1, IP_CRLC_DN_INC, IP_CRLC_DN_DEC,
             c_crlc_teg_down_dec_puc, c_crlc_teg_down_dec_pu);
    if (teg_down_subt_st == 0) {
        t = teg_cat_down_stat_1;
    } else {
        if (TST(puls, 14))
            teg_down_subt_st = Sat_Sub_U16(
                teg_down_subt_st, Get_IP_Word_2D_Table_DWord_YWord(IP_DOWN_SUBT_DEC, maf_kgh));
        t = Sat_Sub_U16(teg_cat_down_stat_1, teg_down_subt_st);
    }
    t = Interp_U16(teg_cat_down_mdl_1, t, c);
    teg_cat_down_mdl_1 = t;
    temp_cat_mdl_1 = t;
    if (!TST(puls, 15)) {
        if (t > c_temp_cat_puc_inh_thd)
            _putbit(1, puls, 15);
    } else if (t < Sat_Sub_U16(c_temp_cat_puc_inh_thd, c_temp_cat_puc_inh_hys)) {
        _putbit(0, puls, 15);
    }

    /* the maximum static temperature, at the reserve's load */
    ZS_U16(pow_dif_max) = pow_dif(eff_iga_bas_cor, eff_iga_min_add_max, tqi_add_max);
    t = teg_stat(maf_add_max >> 8, ZS_U16(pow_dif_max), c_lamb_teg_stat_max);
    t = Sat_Add_S16_v2(t, add_teg_cor);
    teg_stat_max_1 = t >= TEG_MAX ? TEG_MAX : t;
    teg_dyn = teg_cat_up_mdl_1;
    teg_cat_down_mdl = teg_cat_down_mdl_1;
    temp_cat_word = temp_cat_mdl_1 > 0x3DE0U ? 0xFFFFU : (temp_cat_mdl_1 << 2) + 0x840U;
    teg_stat_max = teg_stat_max_1;
}

void Call_Lookup_NR_MPL(void)
{
    Lookup_NR_MPL();
}
