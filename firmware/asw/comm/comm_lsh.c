/*
 * The downstream O2 heater's OBD check, as comm_lsh_2.c's for the upstream
 * one: its state (+1B6H of p_lam_bank1's record) while the heater (+106H
 * its state, +108H its duty) runs in its PWM and battery windows, the
 * energy (+1AEH) from the catalyst's distance to its set temperature by
 * the air mass, the resistance samples (+1B0H, +1B2H above the threshold,
 * +1ACH the last), the result (lv_err_pres_mwss bit 2) and its DTC; its
 * rate-based monitor; and the catalyst diagnosis' enable conditions
 * (coolant, heater ready, speed band, catalyst temperature; result in RL4
 * and state_cat_diag bit 7).
 *
 * Diag_Cat_Eff_Ena is near (vls_down_2.c calls it); the others are far.
 * Callers read nothing else afterwards (tools/callers.py). Replaces
 * comm_lsh.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned char _near Diag_Cat_Eff_Ena(void) __asm__("DIAG_CAT_EFF_ENA");
void Reset_temp_dif_lsh_down_obd2_08e(void) __asm__("RESET_TEMP_DIF_LSH_DOWN_OBD2_08E");
void Reset_state_rbm_lsh_down_obd2_0ac(void) __asm__("RESET_STATE_RBM_LSH_DOWN_OBD2_0AC");
void ClrBits_state_rbm_lsh_down_obd2_0b6(void) __asm__("CLRBITS_STATE_RBM_LSH_DOWN_OBD2_0B6");
void Calc_LSH_Down_OBD2_Temp(void) __asm__("CALC_LSH_DOWN_OBD2_TEMP");
void Calc_RBM_LSH_Down_OBD2(void) __asm__("CALC_RBM_LSH_DOWN_OBD2");
void Diag_DTC_dd274(void) __asm__("DIAG_DTC_DD274");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define W(p, k) (*(unsigned *)((p) + (k)))
#define B(p, k) (*(unsigned char *)((p) + (k)))
#define ST(r)  W(r, 0x1B6)
#define EGY(r) W(r, 0x1AE)
#define DLY(r) B(r, 0x1B8)
#define O(n)   lam_bank_1_lsh_down_obd2_struct_##n
#define U16(n) ZS_U16(n)                      /* expands O() first */

unsigned char _near Diag_Cat_Eff_Ena(void)
{
    unsigned r = ZS_U16(p_lam_bank1);

    if (TST(diag_fd68, 0) && tco > c_tco_min_cat && W(r, 0x106) == 4 && vs >= c_vs_min_cat &&
        vs <= c_vs_max_cat && ZS_U8(lv_cat_diag_cond) > c_temp_cat_min_ls_down_diag) {
        if (!TST(lv_cat_diag_inh_1, 6)) {
            _putbit(1, state_cat_diag, 7);
            return 1;
        }
        if (TST(can_fd58, 12) && !TST(lv_cam_ad_di_ivvt, 9)) {
            ZS_U16(lv_cat_f874) &= 0xFFF7;
            ZS_U16(g_f872) &= 0xFBFF;
            ZS_U16(lv_cat_f874) &= 0xFFFB;
        }
    }
    _putbit(0, state_cat_diag, 7);
    return 0;
}

void Reset_temp_dif_lsh_down_obd2_08e(void)
{
    ZS_U16(temp_dif_lsh_down_obd2) = 0;
    ZS_U8(obd_c904) = 0;
    U16(O(frc_stc_lsh_down_obd2)) = 0;
    U16(O(tcc_stc_lsh_down_obd2)) = 0;
    U16(O(pow_int_lsh_down_obd2)) = 0;
    U16(O(ctr_cycnr_r_lsh_down_obd2)) = 0;
    U16(O(state_lsh_down_obd2)) = 0;
}

void Reset_state_rbm_lsh_down_obd2_0ac(void)
{
    ZS_U8(state_rbm_lsh_down_obd2) = 0;
    ZS_U16(rate_rbm_lsh_down_obd2) = 0xFFFF;
}

void ClrBits_state_rbm_lsh_down_obd2_0b6(void)
{
    ZS_U8(state_rbm_lsh_down_obd2) &= 0xFD;
}

static void restart(unsigned r, unsigned st)
{
    ST(r) = st;
    DLY(r) = 0;
    EGY(r) = 0;
}

void Calc_LSH_Down_OBD2_Temp(void)
{
    unsigned r = ZS_U16(p_lam_bank1);

    if (ST(r) == 7)
        return;
    if (!TST(can_fd58, 9) || TST(lv_pl, 4) || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_cat_diag_inh_1, 11)) {
        restart(r, 0);
        return;
    }
    if (!TST(diag_fd68, 0) || W(r, 0x106) != 4 || vb <= c_vb_min_lsh_down_obd2 || vb >= c_vb_max_lsh_down_obd2 ||
        B(r, 0x108) <= c_pwm_min_lsh_down_obd2 || B(r, 0x108) >= c_pwm_max_lsh_down_obd2) {
        restart(r, 1);
        return;
    }
    if (DLY(r) < c_t_dly_lsh_down_obd2) {
        DLY(r)++;
        ST(r) = 2;
        return;
    }
    if (TST(lv_cat_diag_inh_1, 10)) {
        restart(r, 3);
        if (!TST(lv_cam_ad_di_ivvt, 9))
            ZS_U16(g_f872) &= 0xBFFF;
        return;
    }
    if (temp_cat_word > c_temp_min_lsh_down_obd2) {
        ST(r) = 4;
        EGY(r) = 0;
        return;
    }
    if (EGY(r) < c_egy_min_lsh_down_obd2 || W(r, 0xE6) == W(r, 0x1AC)) {
        /* the heat energy integrated */
        ST(r) = 5;
        ZS_U16(temp_dif_lsh_down_obd2) = Sat_Sub_U16(c_temp_set_lsh_down_obd2, temp_cat_word) >> 6;
        Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh__fac_maf_lsh_down), maf_kgh);
        EGY(r) = Sat_Add_U16_FFFF(EGY(r), Mul_Frac_U16_Sat(ZS_U16(temp_dif_lsh_down_obd2),
                                                           (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_fac_maf_lsh_down)) << 4));
        return;
    }
    /* a new resistance sample */
    ST(r) = 6;
    W(r, 0x1AC) = W(r, 0xE6);
    if (W(r, 0x1B0) < 0x3FF)
        W(r, 0x1B0)++;
    if (W(r, 0xE8) >= c_r_thd_lsh_down_obd2 && W(r, 0x1B2) < 0x3FF)
        W(r, 0x1B2)++;
    if (W(r, 0x1B0) < c_tcc_stc_lsh_down_obd2)
        return;
    ST(r) = 7;
    _putbit(W(r, 0x1B2) > c_frc_stc_lsh_down_obd2, lv_err_pres_mwss, 2);
    W(r, 0x1B4) = W(r, 0x1B2);
    Diag_DTC_dd274();
}

void Calc_RBM_LSH_Down_OBD2(void)
{
    unsigned r = ZS_U16(p_lam_bank1);
    unsigned long q;

    if (!TST(obd_sf, 13))
        return;
    if (!(ZS_U8(state_rbm_lsh_down_obd2) & 1) && ST(r) == 7)
        ZS_U8(state_rbm_lsh_down_obd2) |= 1;
    if (!(ZS_U8(state_rbm_lsh_down_obd2) & 2) && (TST(lv_lam_lim_1_err, 8) || TST(lv_lam_lim_1_err, 12)))
        ZS_U8(state_rbm_lsh_down_obd2) |= 2;
    if (!(ZS_U8(state_rbm_lsh_down_obd2) & 4))
        ZS_U8(state_rbm_lsh_down_obd2) |= 4;
    q = Div_U32_U16_Round32((unsigned long)ZS_U16(ctr_comp_rbm_lsh_down_obd2) << 16,
                            ZS_U16(ctr_cdn_rbm_lsh_down_obd2)) >> 3;
    ZS_U16(rate_rbm_lsh_down_obd2) = q > 0xFFFE ? 0xFFFF : (unsigned)q;
}
