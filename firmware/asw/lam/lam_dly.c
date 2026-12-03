/*
 * Lambda control delays on bank 1 (the structure at p_lam_bank1, read once
 * on entry as the assembly kept it in R8/R9): the delay adaptation's
 * window and controller call (Calc_Cat_VLS_Diag), the filtered lambda,
 * engine speed and MAF with their steadiness (lv_cam_ad_di_ivvt bit 7),
 * the air-mass integral and throttle-gradient sum that release the
 * adaptation (state_lam_ctl2 bit 1), the delay filter and the catalyst
 * factor. Replaces lam_dly.a66. The assembly kept the lambda steadiness
 * in R9 bit 0 (set on every path before it was read: callers.py's "reads
 * R9L" was the BSET/BCLR); its BCMP with bit 7 tests both. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cat_VLS_Diag(void) __asm__("CALC_CAT_VLS_DIAG");
void Calc_MAF_MMV_Dly(void) __asm__("CALC_MAF_MMV_DLY");
void Filt_Lam_Dly_I_Ad(void) __asm__("FILT_LAM_DLY_I_AD");
void Reset_Dc79e_8fa(void) __asm__("RESET_DC79E_8FA");
void Calc_Lam_Dly_CatFac(void) __asm__("CALC_LAM_DLY_CATFAC");
void _near Calc_Lam_Dly_PI(unsigned char *b) __asm__("CALC_LAM_DLY_PI");
void _near ClrBits_Dfd6a_afc(unsigned char *b) __asm__("CLRBITS_DFD6A_AFC");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ctl2 state_lam_ctl2
#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))

/* the adaptation runs with the lambda deviation inside the controller's
   window and the catalyst warm and steady */
static int window_ok(unsigned bank)
{
    return !TST(lv_inh_int_puc_1, 4) && TST(state_lam_ctl, 0) && TST(diag_fd68, 0) && TST(ctl2, 1) &&
           W(0x106) == 4 && tco > c_ti_tco_ad_min && ZS_U8(lv_cat_diag_cond) > c_lam_temp_min_cat_dly &&
           B(0x126) < c_cat_diag_max_dly && (cp_state != 4 || cl_mmv < c_cl_mmv_max_dly);
}

void Calc_Cat_VLS_Diag(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned char f;

    if (window_ok(bank)) {
        int dev = Sat_Add_S16(SW(0x0A) >> 1, SW(0x1E));

        if (dev > SW(0x12) >> 1 && dev < SW(0x14) >> 1) {
            if (TST(state_cat_diag, 13)) {
                _putbit(1, ctl2, 2);
                ClrBits_Dfd6a_afc((unsigned char *)bank);
            } else if (TST(ctl2, 3)) {
                Calc_Lam_Dly_PI((unsigned char *)bank);
            } else {
                W(0x4C) = 0;
                _putbit(1, ctl2, 3);
            }
        } else {
            _putbit(0, ctl2, 2);
            ClrBits_Dfd6a_afc((unsigned char *)bank);
        }
    } else {
        _putbit(0, ctl2, 2);
        ClrBits_Dfd6a_afc((unsigned char *)bank);
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_ip_fac_lam_dly), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_maf_ip_fac_lam_dly), ZS_U8(lv_iga_cc2b));
    f = Get_IP_Byte_3D_Table(CAL_AT(ip_fac_lam_dly__n__maf));
    SW(0x48) = Read_MD_Signed(Sat_Add_S16(SW(0x50), SW(0x54)), f);
}

void Calc_MAF_MMV_Dly(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned d, sum;
    int steady;

    if (!TST(obd_sf, 13)) {
        n_mmv_dly = n_C93C;
        maf_mmv_dly = maf_word;
        lam_bank_1_lam_dly_lam_mv_mmv_dly = lam_bank_1_lam_up_lam_mv;
        return;
    }

    /* lambda: filtered, steady while the filter is close to it */
    SW(0x58) = Interp_S16(SW(0x58), SW(0x0E), c_lam_mv_crlc_dly);
    d = Sat_Sub_S16(SW(0x0E), SW(0x58));
    if ((int)d < 0)
        d = -d;
    if (d < c_lam_mv_dyw_dly) {
        steady = 1;
    } else {
        W(0x58) = W(0x0E);
        steady = 0;
    }

    /* engine speed and air mass, the same way (bit 7) */
    if (!TST(lv_cam_ad_di_ivvt, 9)) {
        n_mmv_dly = Interp_U16(n_mmv_dly, n_C93C, c_n_crlc_dly);
        maf_mmv_dly = Interp_U16(maf_mmv_dly, maf_word, c_maf_crlc_dly);
        if (Abs_Diff_U16(maf_word, maf_mmv_dly) < c_maf_dyw_dly) {
            _putbit(1, lv_cam_ad_di_ivvt, 7);
        } else {
            maf_mmv_dly = maf_word;
            _putbit(0, lv_cam_ad_di_ivvt, 7);
        }
        if (Abs_Diff_U16(n_C93C, n_mmv_dly) >= c_n_dyw_dly) {
            n_mmv_dly = n_C93C;
            _putbit(0, lv_cam_ad_di_ivvt, 7);
        }
    }

    /* the air mass integrated while steady, up to its minimum */
    if (!(steady && TST(lv_cam_ad_di_ivvt, 7))) {
        W(0x5A) = 0;
    } else if (W(0x5A) <= c_maf_int_min_ldc_dly) {
        W(0x5A) = Sat_Add_U16_FFFF(W(0x5A), Mul_U16_Hi(maf_kgh, 0x7FF));
        if (W(0x5A) <= c_maf_int_min_ldc_dly)
            steady = 0;
    }

    /* the throttle gradients summed, decaying every c_tps_grd_dec_dly_sum
       calls; too much movement (bit 4) holds the adaptation off */
    if (c_tps_grd_sum_dly_min > c_tps_grd_sum_dly_max || !(steady && TST(lv_cam_ad_di_ivvt, 7))) {
        W(0x5E) = 0;
        _putbit(0, ctl2, 4);
        B(0x5C) = 0;
    } else {
        sum = Sat_Add_U16_FFFF(W(0x5E), ZS_U8(lv_tps_f4b6));
        B(0x5C)++;
        if (B(0x5C) >= c_tps_grd_dec_dly_sum) {
            B(0x5C) = 0;
            sum = Sat_Sub_U16(sum, c_tps_grd_dec_dly);
        }
        if (sum < c_tps_grd_sum_dly_min) {
            _putbit(0, ctl2, 4);
        } else if (sum > c_tps_grd_sum_dly_max || TST(ctl2, 4)) {
            steady = 0;
            _putbit(1, ctl2, 4);
            if (sum > c_tps_grd_sum_dly_max)
                sum = c_tps_grd_sum_dly_max;
        }
        W(0x5E) = sum;
    }
    _putbit(steady && TST(lv_cam_ad_di_ivvt, 7), ctl2, 1);
}

void Filt_Lam_Dly_I_Ad(void)
{
    lam_bank_1_lam_dly_t_dly_i_ad =
        Interp_S16(lam_bank_1_lam_dly_t_dly_i_ad, lam_bank_1_lam_dly_t_dly_i_sword_1_, c_crlc_dly_ad);
}

void Reset_Dc79e_8fa(void)
{
    ZS_U16(g_c79e) = 0;
    lam_bank_1_lam_dly_t_dly_i_sword_1_ = 0;
}

void Calc_Lam_Dly_CatFac(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_cat_ip_fac_cat_dly), lam_bank_1_cat_eff_struct_cat_diag);
    lam_bank_1_lam_dly_fac_cat_dly = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_cat_dly__cat_diag));
    lam_bank_1_lam_dly_t_dly_i_sword_1_ = lam_bank_1_lam_dly_t_dly_i_ad;
}
