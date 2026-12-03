/*
 * The catalyst efficiency diagnosis (bank 1, the structure at
 * p_lam_bank1): steady conditions (lambda, speed and air mass averages
 * within their dynamics windows, the throttle activity; state_cat_diag
 * bit 2) every other call (lv_inh_fsd_cp bit 1 alternates); the rear
 * sensor's mean over each window (+132H/+13EH), its deviations (+136H max,
 * +138H sum, +13AH last; bit 3 a sign change), the windows' agreement (bit
 * 5) and the ratio of the deviation to the map's (+140H, summed +144H over
 * +142H windows, the result +130H against c_cat_max_diag: lv_inh_fsd_cp
 * bit 2, DTC dd282); the step counter +131H (0 off, 1 ready, 2-3 counting,
 * 4+ evaluate, FFh done). Replaces cat_eff.a66. Callers read no registers
 * afterwards (tools/callers.py: the RH7/R9L entry reads are flags and a
 * quotient written before use).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cat_Eff_Ratio(void) __asm__("CALC_CAT_EFF_RATIO");
void Calc_Cat_MMV(void) __asm__("CALC_CAT_MMV");
void Diag_Cat_Eff_Main(void) __asm__("DIAG_CAT_EFF_MAIN");

void DiagCP_SetActive(void) __asm__("DIAGCP_SETACTIVE");
void Diag_DTC_dd282(void) __asm__("DIAG_DTC_DD282");
void Set_lv_act_diagcps(void) __asm__("SET_LV_ACT_DIAGCPS");
void Set_lv_act_diagcps_43F8(void) __asm__("SET_LV_ACT_DIAGCPS_43F8");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define inh lv_inh_fsd_cp
#define cat state_cat_diag
#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define Z8(n) ZS_U8(n) = 0
#define Z16(n) ZS_U16(n) = 0

void Calc_Cat_Eff_Ratio(void)
{
    if (conf_cat_eff != 1)
        return;
    _putbit(0, inh, 2);
    Z16(lam_bank_1_cat_eff_struct_cat_eff_carrier);
    Z8(lam_bank_1_cat_eff_struct_vls_cyc_step);
    Z16(lam_bank_1_cat_eff_struct_maf_int_ldc_cat);
    Z8(lv_cat_c878);
    Z16(lam_bank_1_cat_eff_struct_tps_grd_sum);
    Z8(lam_bank_1_cat_eff_struct_cat_diag_clc);
    Z16(lam_bank_1_cat_eff_struct_vls_cat_sum);
    Z16(lam_bank_1_cat_eff_struct_vls_cat_mv);
    Z16(lv_cat_c882);
    Z16(lam_bank_1_cat_eff_struct_vls_cat_dif_sum);
    Z16(lv_cat_c886);
    Z16(lv_cat_c88a);
    Z16(lam_bank_1_cat_eff_struct_sum_cat_diag);
    Z8(lam_bank_1_cat_eff_struct_vls_cat_ratio);
    Z16(lam_bank_1_cat_eff_struct_vls_cat_ratio_sum);
}

void Calc_Cat_MMV(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned a, s;
    int stable;

    if (!TST(inh, 1))
        return;
    if (!TST(obd_sf, 13)) {
        n_mmv_cat = n_C93C;
        maf_mmv_cat = maf_word;
        ZS_S16(lam_bank_1_cat_eff_struct_lam_mv_mmv_cat) = lam_bank_1_lam_up_lam_mv;
        return;
    }
    /* lambda, speed and air mass near their averages */
    SW(0x128) = Interp_S16(SW(0x128), SW(0x0E), c_lam_mv_crlc_cat);
    s = Sat_Sub_S16(SW(0x0E), SW(0x128));
    a = (int)s < 0 ? -s : s;
    if (a < c_lam_mv_dyw_cat) {
        stable = 1;
    } else {
        W(0x128) = W(0x0E);
        stable = 0;
    }
    if (!TST(lv_cam_ad_di_ivvt, 9)) {
        n_mmv_cat = Interp_U16(n_mmv_cat, n_C93C, c_n_crlc_cat);
        maf_mmv_cat = Interp_U16(maf_mmv_cat, maf_word, c_maf_crlc_cat);
        if (Abs_Diff_U16(n_C93C, n_mmv_cat) < c_n_dyw_cat) {
            _putbit(1, inh, 3);
        } else {
            n_mmv_cat = n_C93C;
            _putbit(0, inh, 3);
        }
        if (Abs_Diff_U16(maf_word, maf_mmv_cat) >= c_maf_dyw_cat) {
            maf_mmv_cat = maf_word;
            _putbit(0, inh, 3);
        }
    }
    /* enough air mass since */
    if (stable && TST(inh, 3)) {
        if (W(0x12A) <= c_maf_int_min_cat) {
            W(0x12A) = Sat_Add_U16_FFFF(W(0x12A), Mul_U16_Hi(maf_kgh, 0x199));
            if (W(0x12A) <= c_maf_int_min_cat)
                stable = 0;
        }
    } else {
        W(0x12A) = 0;
    }
    /* little throttle activity: its gradients summed, decaying */
    if (c_tps_grd_sum_min <= c_tps_grd_sum_max && stable && TST(inh, 3)) {
        s = Sat_Add_U16_FFFF(W(0x12E), ZS_U8(lv_tps_f4b6));
        if (++B(0x12C) >= c_tps_grd_dec_sum) {
            B(0x12C) = 0;
            s = Sat_Sub_U16(s, c_tps_grd_dec);
        }
        if (s < c_tps_grd_sum_min) {
            _putbit(0, cat, 4);
        } else if (s > c_tps_grd_sum_max || TST(cat, 4)) {
            stable = 0;
            _putbit(1, cat, 4);
        }
        W(0x12E) = s;
    } else {
        W(0x12E) = 0;
        _putbit(0, cat, 4);
        B(0x12C) = 0;
    }
    _putbit(stable && TST(inh, 3), cat, 2);
}

/* the conditions for the diagnosis (and its frequency check) */
static int cond(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_33), n_32);
    if (!TST(state_lam_ctl, 0) || !TST(cat, 2) || vs < c_vs_min_cat || vs > c_vs_max_cat)
        return 0;
    if (Get_IP_Word_2D_Table(CAL_AT(ip_maf_lam_cat_min__n)) >= maf_word)
        return 0;
    if (Get_IP_Word_2D_Table(CAL_AT(ip_maf_lam_cat_max__n)) <= maf_word)
        return 0;
    return !TST(lv_fcut_fast, 6) && cp_state != 5;
}

/* the window's sums cleared */
static void clear_sums(unsigned bank)
{
    W(0x13E) = 0;
    W(0x132) = 0;
    W(0x134) = 0;
    W(0x136) = 0;
    W(0x138) = 0;
    W(0x13A) = 0;
    _putbit(0, cat, 3);
}

/* back to step st (0 off, 1 ready) */
static void restart(unsigned bank, unsigned char st)
{
    B(0x131) = st;
    clear_sums(bank);
}

static int temp_ok(void)
{
    return ZS_U8(lv_cat_diag_cond) > c_temp_min_cat && ZS_U8(lv_cat_diag_cond) < c_temp_max_cat &&
           tco > c_tco_min_cat;
}

void Diag_Cat_Eff_Main(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned mv, a, m;
    int d;

    if (B(0x131) == 0xFF || !TST(obd_sf, 13)) {
        _putbit(0, cat, 5);
        goto out;
    }
    if (TST(inh, 1)) {
        if (cond()) {
            unsigned char t = ZS_U8(lv_cat_diag_cond);

            if (B(0x131) != 0) {                /* the catalyst temperature leaving its window */
                if (t < (unsigned char)sub_r12_13_ret_r4(c_temp_min_cat, c_temp_hys_cat) ||
                    t > (unsigned char)Sat_Add_U8(c_temp_max_cat, c_temp_hys_cat)) {
                    restart(bank, 0);
                    _putbit(0, cat, 5);
                }
            } else if (!TST(cat, 13) && temp_ok()) {
                B(0x131) = 1;
            }
        } else if (B(0x131) != 0) {
            restart(bank, 0);
            _putbit(0, cat, 5);
        }
    }
    if (TST(state_lam_ctl2, 10) && B(0x131) != 0)
        B(0x131)++;
    if (B(0x131) != 0) {
        DiagCP_SetActive();
        if (B(0x131) == 4 && TST(state_lam_ctl2, 10))
            Set_lv_act_diagcps();
    }
    if (!TST(inh, 1) || B(0x131) == 0)
        goto out;
    if (W(0x106) != 4 || (TST(lv_cp_act, 6) && cl_mmv >= c_cl_mmv_max_cat_diag)) {
        _putbit(0, cat, 6);
        _putbit(0, cat, 5);
        restart(bank, 1);
        goto out;
    }
    if (TST(lv_cat_diag_inh_1, 2)) {
        if (TST(can_fd58, 12) && !TST(lv_cam_ad_di_ivvt, 9))
            ZS_U16(g_f872) &= 0x7FFF;
        _putbit(0, cat, 6);
        _putbit(0, cat, 5);
        restart(bank, 1);
        goto out;
    }
    _putbit(1, cat, 6);
    if (B(0x131) <= 1)
        goto out;
    if (B(0x131) >= 4) {                        /* a window done: compare with the last */
        B(0x131) = 2;
        _putbit(0, cat, 5);
        mv = W(0x13E) != 0 ? W(0x132) / W(0x13E) : 0xFFFF;
        if (W(0x134) != 0 && (TST(cat, 3) || W(0x136) < c_vls_cat_mv_delta_max) && mv > c_vls_cat_mv_min &&
            mv < c_vls_cat_mv_max && W(0x134) > c_vls_cat_mv_min && W(0x134) < c_vls_cat_mv_max &&
            Abs_Diff_U16(mv, W(0x134)) < c_vls_cat_mv_dif_max) {
            _putbit(1, cat, 5);
            W(0x134) = mv;
            W(0x13C) = W(0x13E) != 0 ? W(0x138) / W(0x13E) : 0xFFFF;
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_34), n_32);
            Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_11), ZS_U8(lv_iga_cc2b));
            if (TST(abs_def, 4))
                m = Get_IP_Word_3D_Table(CAL_AT(ip_vls_cat_int_max_at__n__maf));
            else
                m = Get_IP_Word_3D_Table(CAL_AT(ip_vls_cat_int_max_mt__n__maf));
            B(0x140) = Div_Frac_U16_Q16(W(0x13C), m << 1) >> 9;
            W(0x144) = Sat_Add_U16_FFFF(W(0x144), B(0x140));
            W(0x142)++;
            B(0x130) = W(0x144) / W(0x142);
            if (W(0x142) > c_sum_min_cat_diag) {
                _putbit(B(0x130) > c_cat_max_diag, inh, 2);
                Diag_DTC_dd282();
                B(0x126) = B(0x130);
                B(0x131) = 0xFF;
            }
        } else {
            W(0x134) = mv;
        }
        W(0x132) = 0;
        W(0x136) = 0;
        W(0x13E) = 0;
        W(0x138) = 0;
        W(0x13A) = 0;
        _putbit(0, cat, 3);
    }
    /* the window: the rear signal summed, its deviation from the last mean */
    W(0x132) = Sat_Add_U16_FFFF(W(0x132), W(0x96));
    W(0x13E)++;
    if (W(0x134) == 0)
        goto out;
    d = Sat_Sub_S16_v2(W(0x134), W(0x96));
    a = d < 0 ? -(unsigned)d : (unsigned)d;
    if (a > W(0x136))
        W(0x136) = a;
    W(0x138) = Sat_Add_U16_FFFF(W(0x138), a);
    if (W(0x13A) != 0 && (d >= 0) != (SW(0x13A) >= 0))
        _putbit(1, cat, 3);
    SW(0x13A) = d;
out:
    if (cond() && !TST(cat, 13) && temp_ok())
        Set_lv_act_diagcps_43F8();
    _putbit(!TST(inh, 1), inh, 1);
}
