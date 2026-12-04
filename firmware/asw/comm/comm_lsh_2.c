/*
 * The upstream O2 heater's OBD check: its state (+1A8H of the bank's
 * lambda record p_lam_bank1: 0 off, 1 not ready, 2 waiting, 3 inhibited,
 * 4 too hot, 5 integrating the heat energy, 6 a resistance sample, 7
 * done) while the heater runs in its PWM and battery windows: the energy
 * (+1A0H) from the exhaust's distance to its set temperature by the air
 * mass, then the samples (+1A2H) and those above the resistance threshold
 * (+1A4H) until enough, the result (lv_act_diagcps bit 12) and its DTC;
 * and its rate-based monitor (IUMPR: the completion ratio, /8, at most
 * 0FFFFH).
 *
 * The heater's record is the one in R9 with lv_cam_ad_di_ivvt bit 9 set
 * (the caller's: cat_ls.c's LS_Diag_Group_2 holds p_lam_bank1 there),
 * else bank 1's at 0C916H; so R9 is a c166_regparam (restored for the
 * caller as before). The other functions take nothing. Callers read
 * nothing afterwards (tools/callers.py). Replaces comm_lsh_2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_temp_dif_lsh_up_obd2_66c(void) __asm__("RESET_TEMP_DIF_LSH_UP_OBD2_66C");
void Calc_LSH_Up_OBD2_Temp(unsigned r9 __attribute__((c166_regparam("R9")))) __asm__("CALC_LSH_UP_OBD2_TEMP");
void Reset_state_rbm_lsh_up_obd2_864(void) __asm__("RESET_STATE_RBM_LSH_UP_OBD2_864");
void ClrBits_state_rbm_lsh_up_obd2_86e(void) __asm__("CLRBITS_STATE_RBM_LSH_UP_OBD2_86E");
void Calc_RBM_LSH_Up_OBD2(void) __asm__("CALC_RBM_LSH_UP_OBD2");
void Diag_DTC_dd266(void) __asm__("DIAG_DTC_DD266");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define W(p, k) (*(unsigned *)((p) + (k)))
#define B(p, k) (*(unsigned char *)((p) + (k)))
#define ST(r)  W(r, 0x1A8)
#define EGY(r) W(r, 0x1A0)
#define DLY(r) B(r, 0x1AA)
#define O(n)   lam_bank_1_lsh_up_obd2_struct_##n
#define U16(n) ZS_U16(n)                      /* expands O() first */

void Reset_temp_dif_lsh_up_obd2_66c(void)
{
    ZS_U16(temp_dif_lsh_up_obd2) = 0;
    ZS_U8(obd_c8f6) = 0;
    U16(O(frc_stc_lsh_up_obd2)) = 0;
    U16(O(tcc_stc_lsh_up_obd2)) = 0;
    U16(O(pow_int_lsh_up_obd2)) = 0;
    U16(O(ctr_cycnr_r_lsh_up_obd2)) = 0;
    U16(O(state_lsh_up_obd2)) = 0;
}

static void restart(unsigned r, unsigned st)
{
    ST(r) = st;
    DLY(r) = 0;
    EGY(r) = 0;
}

void Calc_LSH_Up_OBD2_Temp(unsigned r9 __attribute__((c166_regparam("R9"))))
{
    unsigned r = ZS_U16(p_lam_bank1), h = TST(lv_cam_ad_di_ivvt, 9) ? r9 : 0xC916;

    if (ST(r) == 7)
        return;
    if (!TST(can_fd58, 9) || TST(lv_pl, 4) || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_cat_diag_inh_1, 9)) {
        restart(r, 0);
        return;
    }
    if (!TST(state_lam_ctl2, 8) || W(h, 0) != 4 || vb <= c_vb_min_lsh_up_obd2 || vb >= c_vb_max_lsh_up_obd2 ||
        B(h, 2) <= c_pwm_min_lsh_up_obd2 || B(h, 2) >= c_pwm_max_lsh_up_obd2) {
        restart(r, 1);
        return;
    }
    if (DLY(r) < c_t_dly_lsh_up_obd2) {
        DLY(r)++;
        ST(r) = 2;
        return;
    }
    if (TST(lv_cat_diag_inh_1, 8)) {
        restart(r, 3);
        if (!TST(lv_cam_ad_di_ivvt, 9))
            ZS_U16(g_f872) &= 0xDFFF;
        return;
    }
    if (teg_dyn > c_temp_min_lsh_up_obd2) {
        ST(r) = 4;
        EGY(r) = 0;
        return;
    }
    if (EGY(r) < c_egy_min_lsh_up_obd2 || W(r, 0xC4) == W(r, 0x19E)) {
        /* the heat energy integrated */
        ST(r) = 5;
        ZS_U16(temp_dif_lsh_up_obd2) = Sat_Sub_U16(c_temp_set_lsh_up_obd2, teg_dyn) >> 4;
        Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh__fac_maf_lsh_up), maf_kgh);
        EGY(r) = Sat_Add_U16_FFFF(EGY(r), Mul_Frac_U16_Sat(ZS_U16(temp_dif_lsh_up_obd2),
                                                           (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_fac_maf_lsh_up)) << 4));
        return;
    }
    /* a new resistance sample */
    ST(r) = 6;
    W(r, 0x19E) = W(r, 0xC4);
    if (W(r, 0x1A2) < 0x3FF)
        W(r, 0x1A2)++;
    if (W(r, 0xC6) >= c_r_thd_lsh_up_obd2 && W(r, 0x1A4) < 0x3FF)
        W(r, 0x1A4)++;
    if (W(r, 0x1A2) < c_tcc_stc_lsh_up_obd2)
        return;
    ST(r) = 7;
    _putbit(W(r, 0x1A4) > c_frc_stc_lsh_up_obd2, lv_act_diagcps, 12);
    W(r, 0x1A6) = W(r, 0x1A4);
    Diag_DTC_dd266();
}

void Reset_state_rbm_lsh_up_obd2_864(void)
{
    ZS_U8(state_rbm_lsh_up_obd2) = 0;
    ZS_U16(rate_rbm_lsh_up_obd2) = 0xFFFF;
}

void ClrBits_state_rbm_lsh_up_obd2_86e(void)
{
    ZS_U8(state_rbm_lsh_up_obd2) &= 0xFD;
}

void Calc_RBM_LSH_Up_OBD2(void)
{
    unsigned r = ZS_U16(p_lam_bank1);
    unsigned long q;

    if (!TST(obd_sf, 13))
        return;
    if (!(ZS_U8(state_rbm_lsh_up_obd2) & 1) && ST(r) == 7)
        ZS_U8(state_rbm_lsh_up_obd2) |= 1;
    if (!(ZS_U8(state_rbm_lsh_up_obd2) & 2) && (TST(lv_lam_lim_1_err, 3) || TST(lv_lam_lim_1_err, 11)))
        ZS_U8(state_rbm_lsh_up_obd2) |= 2;
    if (!(ZS_U8(state_rbm_lsh_up_obd2) & 4))
        ZS_U8(state_rbm_lsh_up_obd2) |= 4;
    q = Div_U32_U16_Round32((unsigned long)ZS_U16(ctr_comp_rbm_lsh_up_obd2) << 16,
                            ZS_U16(ctr_cdn_rbm_lsh_up_obd2)) >> 3;
    ZS_U16(rate_rbm_lsh_up_obd2) = q > 0xFFFE ? 0xFFFF : (unsigned)q;
}
