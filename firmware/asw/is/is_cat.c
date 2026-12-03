/*
 * The idle speed set point n_sp_is: the base maps by coolant and start
 * temperature (manual/automatic, drive, A/C: n_sp_is_base_0..5), the
 * selection with the catalyst-heating additions and the creep reduction
 * (lv_n_sp_is_sel), the highest of it, the battery, vehicle-speed and
 * cooling-fan minimums (plus the IVVT limp-home addition), ramped
 * (n_sp_is_ramp x 4, at a rate by the set point's last step or the
 * IVVT transition) and corrected; its correction for the speed controller
 * (n_sp_is_cor), the speed difference n_dif with its filter, and the
 * battery-voltage switch (lv_maf_puls bit 5, with on/off delays).
 * lv_maf_puls bits: 3/4 the filter's state, 6 the selection's, 7 the last
 * automatic flag, 8/9 the coolant hysteresis, 10 the last catalyst-heating
 * flag, 11 the last IVVT limp-home flag, 12 a ramp running. Replaces
 * is_cat.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Init_N_SP_IS(void) __asm__("INIT_N_SP_IS");
void Tail_Calc_N_SP_Add_Cat_b92(void) __asm__("TAIL_CALC_N_SP_ADD_CAT_B92");
void Calc_N_SP_IS_Sel(void) __asm__("CALC_N_SP_IS_SEL");
void Calc_N_SP_IS_Base(void) __asm__("CALC_N_SP_IS_BASE");
void Calc_N_SP_Add_Cat(void) __asm__("CALC_N_SP_ADD_CAT");
void Calc_N_SP_IS_Cor(void) __asm__("CALC_N_SP_IS_COR");
void Calc_N_DIF(void) __asm__("CALC_N_DIF");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define puls lv_maf_puls
#define W(n) ZS_U16(n)
#define BASE ((unsigned *)n_sp_is_base_0__addr)        /* n_sp_is_base_0..5 */
#define SEL W(lv_n_sp_is_sel)
#define RAMP W(n_sp_is_ramp)
#define AT TST(abs_def, 4)                              /* automatic */

static unsigned max(unsigned a, unsigned b)
{
    return a > b ? a : b;
}

void Init_N_SP_IS(void)
{
    unsigned v;

    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_9), tco);
    n_max_tol_st = Get_IP_Byte_2D_Table(CAL_AT(ip_n_max_tol_st));
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_4), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_n_sp_is), tco_st);
    if (AT)
        v = Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_is_at));
    else
        v = Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_is_mt));
    SEL = v;
    W(n_sp_is_base_sel) = v;
    n_sp_is = v;
    n_sp_is_dif = 0;
    W(n_sp_is_add_cfa) = 0;
    W(n_sp_is_min_vs) = 0;
    W(n_sp_is_add_vb) = 0;
    RAMP = n_sp_is << 2;
    W(n_sp_is_prev) = n_sp_is;
    n_dif_st = (unsigned)n_max_tol_st << 5;
    n_sp_is_cor = n_sp_is;
    vb_mmv = 0x89;
    W(vb_filt_idle) = 0x89D8;
    W(t_dly_vb_off) = 0;
    W(t_dly_vb_on) = 0;
    _putbit(0, puls, 5);
    _putbit(0, puls, 12);
    _putbit(TST(lv_diag_trip_avl_ivvt, 2), puls, 11);
    W(n_sp_is_ramp_rate) = 0;
    W(t_hys_n_sp_dif) = 0;
    ZS_U8(tco_prev_idle) = tco;
    _putbit(TST(abs_def, 2), puls, 7);
    _putbit(0, puls, 8);
}

void Tail_Calc_N_SP_Add_Cat_b92(void)
{
    Calc_N_SP_Add_Cat();
}

/* the base less the creep reduction when moving (manual) */
static unsigned creep(unsigned base)
{
    if (vs <= c_vs_min_crp)
        return base;
    return Sat_Sub_U16(base, Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(0x4A52), tco, tco_st));
}

/* the selection with the catalyst-heating additions */
static unsigned sel_ch(unsigned base)
{
    if (AT)
        return Sat_Add_U16_FFFF(base, TST(lv_act_aj, 6) ? W(n_sp_is_add_ch1) : W(n_sp_is_add_ch0));
    return creep(Sat_Add_U16_FFFF(base, W(n_sp_is_add_conv)));
}

static unsigned ramp_rate_dif(void)
{
    return Get_IP_Byte_2D_Table_DWord_YWord(IP2D(0x4A4A), n_sp_is_dif + 0x8000U);
}

void Calc_N_SP_IS_Sel(void)
{
    unsigned base, m;
    unsigned char a;

    if (n_C93C > c_n_max_idle_calc)
        goto out;
    if (TST(lv_im_acin, 4))
        base = !AT ? BASE[3] : TST(lv_act_aj, 6) ? BASE[5] : BASE[4];
    else
        base = !AT ? BASE[0] : TST(lv_act_aj, 6) ? BASE[2] : BASE[1];
    W(n_sp_is_base_sel) = base;
    if (TST(lv_ch, 3) && !TST(puls, 10)) {
        SEL = sel_ch(base);
        _putbit(0, puls, 6);
    } else {
        if (TST(lv_ch, 3))
            SEL = sel_ch(base);
        else if (!AT)
            SEL = creep(base);
        else
            SEL = base;
        _putbit(1, puls, 6);
    }
    _putbit(TST(lv_ch, 3), puls, 10);

    /* the battery-voltage addition */
    W(vb_filt_idle) = Interp_U16(W(vb_filt_idle), (unsigned)vb << 8, (unsigned)c_crlc_vb << 8);
    vb_mmv = (W(vb_filt_idle) + 0x80) >> 8;
    if (!TST(puls, 5))
        W(n_sp_is_add_vb) = 0;
    else if (!TST(abs_def, 2))
        W(n_sp_is_add_vb) = Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x4A42), vb_mmv) >> 2;
    else if (vs < c_dri_vs_min_vb)
        W(n_sp_is_add_vb) = Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x4A3A), vb_mmv) >> 2;
    else
        W(n_sp_is_add_vb) = 0;
    if (vs != 0 && !TST(lv_cam_err, 8))
        W(n_sp_is_min_vs) = AT ? c_n_min_vs_at : c_n_min_vs_mt;
    else
        W(n_sp_is_min_vs) = 0;
    if (state_cfa == 3)
        W(n_sp_is_add_cfa) = TST(lv_im_acin, 4) ? c_n_sp_add_cfa_acin : c_n_sp_add_cfa;
    else
        W(n_sp_is_add_cfa) = 0;

    m = max(max(max(SEL, W(n_sp_is_add_vb)), W(n_sp_is_min_vs)), W(n_sp_is_add_cfa));
    if (TST(lv_diag_trip_avl_ivvt, 2))
        m = Sat_Add_U16_FFFF(m, c_n_sp_is_slv_ivvt_scg_add);

    /* after a change of the automatic flag, hold the step while the
       coolant moves (c_tco_hys_n_sp_is_dif) for c_t_hys_n_sp_is_dif */
    if (TST(abs_def, 2) != TST(puls, 7)) {
        W(t_hys_n_sp_dif) = 1;
        _putbit(1, puls, 9);
        _putbit(0, puls, 8);
    } else if (!TST(puls, 9)) {
        _putbit(0, puls, 8);
    } else if (W(t_hys_n_sp_dif) > c_t_hys_n_sp_is_dif) {
        _putbit(0, puls, 9);
        _putbit(0, puls, 8);
    } else {
        a = subtract_r12_r13_negate_if_not_rets_r4(tco, ZS_U8(tco_prev_idle));
        if (a >= c_tco_hys_n_sp_is_dif)
            _putbit(1, puls, 8);
        W(t_hys_n_sp_dif)++;
    }
    if (!TST(puls, 8) && m != W(n_sp_is_prev))
        n_sp_is_dif = Sat_Sub_S16_v2(m, W(n_sp_is_prev));
    W(n_sp_is_prev) = m;
    ZS_U8(tco_prev_idle) = tco;
    _putbit(TST(abs_def, 2), puls, 7);

    /* the ramp: its rate at an IVVT limp-home transition, else by the step */
    if (TST(lv_diag_trip_avl_ivvt, 2) != TST(puls, 11)) {
        W(n_sp_is_ramp_rate) = (unsigned)(TST(lv_diag_trip_avl_ivvt, 2) ? c_n_sp_is_tra_ivvt_scg_0_1
                                                                         : c_n_sp_is_tra_ivvt_scg_1_0) << 3;
        _putbit(1, puls, 12);
    } else if (!TST(puls, 12)) {
        W(n_sp_is_ramp_rate) = ramp_rate_dif();
    }
    if ((m << 2) != RAMP)
        RAMP = Ramp_Toward_U16(m << 2, RAMP, W(n_sp_is_ramp_rate));
    else
        _putbit(0, puls, 12);
    m = RAMP >> 2;
    if (!TST(puls, 6) && (RAMP >> 2) < SEL) {
        m = SEL;
        RAMP = SEL << 2;
    }
    m = Sat_Add_U16_FFFF(m, W(lv_lam_f756));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_fac_n_sp_is), tco);
    a = Ret_Const_fe0f(n_sp_is_adj_asa, Get_IP_Byte_2D_Table(CAL_AT(ip_fac_n_sp_is__tco)));
    n_sp_is = Sat_Add_U16_FFFF(m, a);
    n_sp_is_ratio = Div_Frac_U16_Q16(n_C93C, n_sp_is << 3);
out:
    _putbit(TST(lv_diag_trip_avl_ivvt, 2), puls, 11);
}

void Calc_N_SP_IS_Base(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_4), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_n_sp_is), tco_st);
    BASE[0] = Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_is_mt));
    BASE[1] = Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_is_at));
    BASE[2] = Get_IP_Word_3D_Table(CAL_AT(ip_dri_n_sp_is));
    BASE[3] = Get_IP_Word_3D_Table(CAL_AT(ip_acin_n_sp_is_mt));
    BASE[4] = Get_IP_Word_3D_Table(CAL_AT(ip_acin_n_sp_is_at));
    BASE[5] = Get_IP_Word_3D_Table(CAL_AT(ip_dri_acin_n_sp_is));
    if (n_C93C > c_n_max_idle_calc)
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_9), tco);
    n_max_tol_st = Get_IP_Byte_2D_Table(CAL_AT(ip_n_max_tol_st));
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4)) {
        /* the battery-voltage switch, with its on and off delays */
        if (vb < c_vb_n_min_add_on) {
            W(t_dly_vb_off) = 0;
            if (((unsigned)c_t_n_min_add_on << 1) > W(t_dly_vb_on))
                W(t_dly_vb_on)++;
            else
                _putbit(1, puls, 5);
            return;
        }
        if (vb > c_vb_n_min_add_off) {
            W(t_dly_vb_on) = 0;
            if (((unsigned)c_t_n_min_add_off << 1) > W(t_dly_vb_off))
                W(t_dly_vb_off)++;
            else
                _putbit(0, puls, 5);
            return;
        }
    }
    W(t_dly_vb_off) = 0;
    W(t_dly_vb_on) = 0;
}

void Calc_N_SP_Add_Cat(void)
{
    unsigned char k;

    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco__n_sp_add_cat), tco);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_amp__n_sp_add_cat), amp);
    W(n_sp_is_add_ch1) = Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_add_cat_at_dri));
    k = Get_IP_Byte_2D_Table_DWord_YWord(IP2D(0x4A32), t_ast);
    W(n_sp_is_add_ch0) = Read_MulDiv_MD(Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_add_cat_at)), k);
    W(n_sp_is_add_conv) = Read_MulDiv_MD(Get_IP_Word_3D_Table(CAL_AT(ip_n_sp_add_cat_mt)), k);
}

void Calc_N_SP_IS_Cor(void)
{
    unsigned f, d, hi, v;
    int low;

    if (lc_n_sp_is_cor_calc == 0 || n_C93C > c_n_max_idle_calc)
        return;
    f = c_fac_n_sp_is_cor < 0x80 ? c_fac_n_sp_is_cor : 0x80;
    n_sp_is_cor_2 = Mul_Frac_Sat_x2(n_C93C, f);
    d = Sat_Sub_U16(n_sp_is_cor_2, n_sp_is);
    n_sp_is_cor_add = d < c_n_sp_is_add_lpf_thd ? d : c_n_sp_is_add_lpf_thd;
    hi = n_sp_is + c_n_sp_is_add_lpf_thd;
    /* the speed well above the set point (or the engine not running): the
       full correction, filtered */
    low = !TST(lv_ct, 0) || hi < n_sp_is_cor_2;
    n_sp_is_cor_add_lp_inp = low ? n_sp_is_cor_add : 0;
    n_sp_is_cor_add_mmv = Interp_U16(n_sp_is_cor_add_mmv, n_sp_is_cor_add_lp_inp,
                                     (unsigned)c_crlc_n_sp_is_cor << 8);
    if ((unsigned)(n_sp_is + c_n_sp_is_add_act_min) < n_C93C) {
        if (low) {
            n_sp_is_cor_1 = n_sp_is_cor_2;
        } else {
            v = n_sp_is + n_sp_is_cor_add_mmv;
            if (v > 0x1FE0)
                v = 0x1FE0;
            n_sp_is_cor_3 = v;
            n_sp_is_cor_1 = v;
        }
        n_sp_is_cor = max(n_sp_is_cor_1, n_sp_is);
    } else {
        n_sp_is_cor_1 = n_sp_is;
        n_sp_is_cor = n_sp_is;
    }
}

void Calc_N_DIF(void)
{
    unsigned frac;

    if (n_C93C > c_n_max_idle_calc)
        return;
    n_dif = n_sp_is - n_C93C;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14)) {
        if (TST(puls, 3)) {
            /* filtered only while falling, slowly below -150 */
            if (n_dif >= 0) {
                frac = 0;
                _putbit(0, puls, 4);
            } else if (n_dif_3 > n_dif) {
                frac = 0xFFFF;
                _putbit(0, puls, 4);
            } else if (TST(puls, 4) || n_dif <= -150) {
                frac = (unsigned)c_n_dif_crlc << 8;
                _putbit(1, puls, 4);
            } else {
                frac = 0xFFFF;
            }
            n_dif_mmv = Interp_S16(n_dif_mmv, n_dif, frac);
        } else {
            _putbit(1, puls, 3);
            n_dif_mmv = n_dif;
            _putbit(1, puls, 4);
        }
        if (n_dif_mmv > 0)
            n_dif_mmv = 0;
        else if (n_dif_mmv < c_n_dif_min_mmv)
            n_dif_mmv = c_n_dif_min_mmv;
    } else {
        n_dif_mmv = 0;
        _putbit(0, puls, 3);
    }
    n_dif_3 = n_dif_2;
    n_dif_2 = n_dif_1;
    n_dif_1 = n_dif;
    if (lc_n_sp_is_cor_calc == 0)
        n_dif_cor = n_dif - Read_MD_Signed(n_dif_mmv, c_n_dif_fac);
    else
        n_dif_cor = n_sp_is_cor - n_C93C;
    n_dif_st = ((unsigned)n_max_tol_st << 5) - n_C93C;
}
