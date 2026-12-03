/*
 * Lambda closed-loop control, bank 1: the controller's limits, the
 * regulation (the P-jump delays, the I and P steps, the limit and
 * purge-close timers, the mean value) and the injection-time adaptation's
 * additive and factor values. The bank structure is p_lam_bank1's (read
 * once on entry); its fields by byte offset:
 *   0A ti_lam default   0C last ti_lam    0E/10 copies of 42/44
 *   12/14 lambda min/max  16 adaptation factor  18 adaptation additive
 *   1A-20 their scaled values  22 P-jump counter  23/26/27 its snapshots
 *   28-2E the P-jump delays  30/32 maf snapshots  34 phase (0 I, 1 P)
 *   36/38 the limit and purge-close timers  3C/3E the stored adaptation
 *   40 ti_lam  42 its mean  44 its filtered mean  48/62 delay inputs
 *
 * Two values come from the caller's registers, as the assembly left them:
 * LamCtl_Regulation adds R7 to ti_lam with lv_cam_ad_di_ivvt bit 9 set,
 * which is the caller's R7 unless one of the delay or step paths set it
 * (Calc_Lam_Ctl_Limits passes its own caller's on), and
 * Calc_TI_AD_ADD_MMV's correction step is the caller's R6 unless an
 * evaluation set it this time. Both are c166_regparam; R6-R9 are restored.
 * Replaces lam_close.a66. Callers read no other registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_lam_bank_1_lam_up_ti_ad_ad_c6c(void) __asm__("RESET_LAM_BANK_1_LAM_UP_TI_AD_AD_C6C");
void Reset_Dc788_c76(void) __asm__("RESET_DC788_C76");
void Reset_Dfd66_c88(void) __asm__("RESET_DFD66_C88");
void CanPurge_Set_Close_2(void) __asm__("CANPURGE_SET_CLOSE_2");
void Calc_Lam_Ctl_Limits(unsigned r7 __attribute__((c166_regparam("R7")))) __asm__("CALC_LAM_CTL_LIMITS");
void Calc_TI_AD_ADD_MMV(unsigned r6 __attribute__((c166_regparam("R6")))) __asm__("CALC_TI_AD_ADD_MMV");
void LamCtl_Regulation(unsigned bank, unsigned r7 __attribute__((c166_regparam("R7"))))
    __asm__("LAMCTL_REGULATION");
void _near Set_lv_cp_set_close(unsigned bank) __asm__("SET_LV_CP_SET_CLOSE");
void Calc_Lam_MV_Dyw(void) __asm__("CALC_LAM_MV_DYW");

#define TST(w, n) (((w) & (1U << (n))) != 0)

#define W(k)  (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k)  (*(unsigned char *)(bank + (k)))

#define ctl  state_lam_ctl
#define ctl2 state_lam_ctl2

void Reset_lam_bank_1_lam_up_ti_ad_ad_c6c(void)
{
    lam_bank_1_lam_up_ti_ad_add_mmv = 0;
    lam_bank_1_lam_up_ti_ad_fac_mmv = 0;
}

void Reset_Dc788_c76(void)
{
    ZS_U16(g_c788) = lam_bank_1_lam_up_ti_ad_add_mmv;
    ZS_U16(g_c78a) = lam_bank_1_lam_up_ti_ad_add_mmv;
}

void Reset_Dfd66_c88(void)
{
    _putbit(0, ctl, 7);
    _putbit(0, ctl, 8);
    _putbit(0, ctl, 10);
    _putbit(0, ctl, 15);
    _putbit(0, ctl, 4);
    lam_bank_1_lam_up_lam_up_carrier = 0;
    lam_bank_1_lam_up_lam_p_ctr = 0;
    lam_bank_1_lam_up_lam_ctr_cycnr = 0;
    ZS_U16(g_c782) = 0;
    ZS_U16(g_c784) = 0;
    lam_bank_1_lam_up_lam_mv_lpf = 0;
    lam_bank_1_lam_up_lam_mv = 0;
    lam_bank_1_lam_up_lam = 0;
    _putbit(0, lv_cp_set_close, 2);
    _putbit(0, lv_cp_set_close, 3);
}

/* the purge valve may close once the coolant is above the minimum for its
   start temperature (the idle-switch map with bit 14) */
void CanPurge_Set_Close_2(void)
{
    if (conf_lam == 0 || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4))
        return;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14)) {
        if (TST(lv_cp_set_close, 3))
            return;
        Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), tco_st);
        if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min_is__tco_st)) < tco)
            _putbit(1, lv_cp_set_close, 3);
    } else {
        if (TST(lv_cp_set_close, 2))
            return;
        Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_8), tco_st);
        if (Get_IP_Byte_2D_Table(CAL_AT(ip_tco_lam_min__tco_st)) < tco)
            _putbit(1, lv_cp_set_close, 2);
    }
}

void Calc_Lam_Ctl_Limits(unsigned r7 __attribute__((c166_regparam("R7"))))
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(ctl2, 8) && TST(ctl, 0))
        _putbit(1, ctl, 7);
    else
        _putbit(0, ctl, 7);
    if (TST(ctl, 7) && TST(ctl2, 10) && !TST(ctl2, 9))
        _putbit(0, ctl, 7);
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_lam_min), tco);
    if (W(0x16) == 0) {
        if (TST(ctl, 7)) {
            SW(0x12) = c_lam_ini_min;
            SW(0x14) = c_lam_ini_max;
        } else {
            W(0x12) = Get_IP_Word_2D_Table(CAL_AT(ip_lam_min__tco)) + 0x8000;
            SW(0x14) = c_lam_max;
        }
    } else if (SW(0x16) > 0) {
        if (TST(ctl, 7)) {
            SW(0x12) = c_lam_ini_min;
            SW(0x14) = Sat_Sub_S16(c_lam_ini_max, SW(0x16));
        } else {
            W(0x12) = Get_IP_Word_2D_Table(CAL_AT(ip_lam_min__tco)) + 0x8000;
            SW(0x14) = Sat_Sub_S16(c_lam_max, SW(0x16));
        }
    } else {
        if (TST(ctl, 7)) {
            SW(0x12) = Sat_Sub_S16(c_lam_ini_min, SW(0x16));
            SW(0x14) = c_lam_ini_max;
        } else {
            int v = Sat_Sub_S16((int)(Get_IP_Word_2D_Table(CAL_AT(ip_lam_min__tco)) + 0x8000), SW(0x16));

            SW(0x12) = v > c_lam_min ? c_lam_min : v;
            SW(0x14) = c_lam_max;
        }
    }
    if (TST(ctl, 0))
        LamCtl_Regulation(bank, r7);
    else
        Set_lv_cp_set_close(bank);
    if (B(0x34) == 1)
        Calc_Lam_MV_Dyw();
    if (B(0x34) != 0)
        B(0x34)--;
}

/* the delay time left of the P-jump: d - in_62 - maf_in, 32 bits */
static unsigned long dly(unsigned bank, unsigned d)
{
    return (unsigned long)d - W(0x62) - (unsigned long)(long)SW(0x48);
}

#define U16SAT(x) Sat_U16_IfOvf((unsigned)(x), (unsigned)((x) >> 16))

/* the I or P step from its table value and factor */
#define STEP(tab, fac) ((unsigned)(tab) * (fac))

void Calc_TI_AD_ADD_MMV(unsigned r6 __attribute__((c166_regparam("R6"))))
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(state_out_act, 12) && tco <= c_ti_tco_ad_min) {
        int v;

        _putbit(1, lv_cp_set_close, 5);
        _putbit(0, ctl, 1);
        Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_2_8), tco);
        Get_IP_Word_X_Axis(CAL_AT(sst_ti_ad_add_gmw), W(0x18) + 0x8000);
        v = Read_MD_Signed(SW(0x18), Get_IP_Byte_3D_Table(CAL_AT(ip_ti_ad_add_fac__tco__ti_ad)));
        SW(0x3C) = Clamp_S16(v, c_ti_ad_add_min, c_ti_ad_add_max);
        Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_2_8), tco);
        Get_IP_Word_X_Axis(CAL_AT(sst_ti_ad_fak_gmw), W(0x16) + 0x8000);
        v = Read_MD_Signed(SW(0x16), Get_IP_Byte_3D_Table(CAL_AT(ip_ti_ad_fac_fac__tco__ti_fac)));
        SW(0x3E) = Clamp_S16(v, c_ti_ad_fac_min, c_ti_ad_fac_max);
        goto out;
    }
    _putbit(0, lv_cp_set_close, 5);
    if (!TST(ctl, 0))
        goto out;
    if (!TST(state_out_act, 12) &&
        (tia >= c_ti_tia_ad_max || maf_word >= c_ti_maf_ad_max || !TST(ctl, 5) ||
         !TST(lv_cam_ad_di_ivvt, 8) || TST(lv_err_maf_tps_ratio_2, 5) || TST(lv_maf_puls, 0) ||
         TST(lv_fcut_fast, 13) || TST(lv_inh_int_puc_1, 2))) {
        _putbit(0, ctl, 1);
        _putbit(0, ctl, 13);
        _putbit(0, ctl, 12);
        if (TST(lv_inh_int_puc_1, 0)) {
            W(0x18) = 0;
            W(0x16) = 0;
        }
        goto out;
    }
    _putbit(1, ctl, 1);
    /* the evaluation every so many P-jumps (idle or part load) */
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14)) {
        if (!TST(ctl, 13)) {
            B(0x27) = B(0x22);
            _putbit(1, ctl, 13);
            _putbit(0, ctl, 12);
        } else if ((unsigned char)(B(0x22) - B(0x27)) >= c_lam_ad_sum_p_is) {
            _putbit(0, ctl, 13);
            _putbit(1, ctl, 11);
            r6 = (unsigned)c_ti_ad_cor_crlc_is << 8;
        } else {
            _putbit(0, ctl, 11);
        }
    } else {
        if (!TST(ctl, 12)) {
            B(0x27) = B(0x22);
            _putbit(1, ctl, 12);
            _putbit(0, ctl, 13);
        } else if ((unsigned char)(B(0x22) - B(0x27)) >= c_lam_ad_sum_p) {
            _putbit(0, ctl, 12);
            _putbit(1, ctl, 11);
            r6 = (unsigned)c_ti_ad_cor_crlc << 8;
        } else {
            _putbit(0, ctl, 11);
        }
    }
    if (!TST(ctl, 11))
        goto out;
    _putbit(0, ctl, 11);
    {
        _Bool upd = 1;

        if (n_C93C < c_ti_n_ad_add_max && maf_word < c_ti_maf_ad_add_max) {
            int t = Mul_S16_Hi(Mul_S16_Hi(SW(0x42), tib), r6);

            SW(0x18) = Clamp_S16(Sat_Add_S16(SW(0x18), t), c_ti_ad_add_min, c_ti_ad_add_max);
        } else if (n_C93C < c_ti_n_ad_fac_max && n_C93C > c_ti_n_ad_fac_min &&
                   maf_word < c_ti_maf_ad_fac_max && maf_word > c_ti_maf_ad_fac_min) {
            int t = Mul_S16_Hi(SW(0x42), r6);

            SW(0x16) = Clamp_S16(Sat_Add_S16(SW(0x16), t), c_ti_ad_fac_min, c_ti_ad_fac_max);
        } else {
            upd = 0;
        }
        if (upd) {
            int k = Mul_S16_Hi(SW(0x42), r6);

            SW(0x40) = Sat_Sub_S16(SW(0x40), k);
            SW(0x42) = Sat_Sub_S16(SW(0x42), k);
            SW(0x44) = Sat_Sub_S16(SW(0x44), k);
        }
    }
out:
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_26), n_32);
    {
        /* the stored values while the adaptation is held (cold) */
        _Bool held = TST(lv_cp_set_close, 5);
        int fac = held ? SW(0x3E) : SW(0x16);
        int add = held ? SW(0x3C) : SW(0x18);
        unsigned k;

        SW(0x1A) = Read_MD_Signed(fac, (unsigned char)Read_Byte_Far(CAL_AT(id_ti_ad_fac__n)));
        k = (unsigned char)Read_Byte_Far(CAL_AT(id_ti_ad_add__n));
        SW(0x1C) = Read_MD_Signed(MulDiv_Round_S16(c_ti_n_ad_add_max, add, n_C93C), k);
    }
    SW(0x1E) = Div_Q16_Round(SW(0x1C), tib << 1);
    W(0x0A) = W(0x40);
    W(0x0E) = W(0x42);
    W(0x10) = W(0x44);
    SW(0x20) = Sat_Add_S16_v2(0x7FFF, Sat_Add_S16(SW(0x1A), SW(0x0A)) / 2);
}

void LamCtl_Regulation(unsigned bank, unsigned r7 __attribute__((c166_regparam("R7"))))
{
    unsigned char ph;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 14) && !TST(ctl, 8)) {
        /* idle */
        if (TST(ctl2, 10)) {
            unsigned long d;

            r7 = TST(lv_conf_mis, 10) ? c_t_lam_dly_neg_is_at : c_t_lam_dly_neg_is;
            d = dly(bank, r7);
            W(0x2C) = U16SAT(d);
            if (TST(ctl2, 9)) {
                B(0x34) = (W(0x2C) >> 9) + 1;
                W(0x32) = W(0x48);
            } else {
                r7 = TST(lv_conf_mis, 10) ? c_t_lam_dly_pos_is_at : c_t_lam_dly_pos_is;
                if (W(0x2C) == 0) {
                    unsigned long e = (unsigned long)r7 - d;

                    W(0x28) = U16SAT(e);
                } else {
                    W(0x28) = r7;
                }
                B(0x34) = (W(0x28) >> 9) + 1;
                W(0x30) = W(0x48);
            }
        }
        ph = B(0x34);
        if (ph <= 1) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_maf__ti_lam), ZS_U8(lv_iga_cc2b));
            if (ph == 0) {
                if (!TST(ctl2, 9)) {
                    r7 = STEP(Get_IP_Byte_2D_Table(CAL_AT(ip_lam_neg_i_is__maf)), c_lam_fac_i);
                    SW(0x40) = Sat_Sub_S16_Min(SW(0x40), r7);
                } else {
                    r7 = STEP(Get_IP_Byte_2D_Table(CAL_AT(ip_lam_pos_i_is__maf)), c_lam_fac_i);
                    W(0x40) = Sat_Add_U16(r7, W(0x40));
                }
            } else {
                if (!TST(ctl2, 9)) {
                    r7 = STEP(Get_IP_Byte_2D_Table(CAL_AT(ip_lam_neg_p_is__maf)), c_lam_fac_p);
                    SW(0x40) = Sat_Sub_S16_Min(SW(0x40), r7);
                } else {
                    r7 = STEP(Get_IP_Byte_2D_Table(CAL_AT(ip_lam_pos_p_is__maf)), c_lam_fac_p);
                    W(0x40) = Sat_Add_U16(r7, W(0x40));
                }
            }
        } else {
            W(0x40) = W(0x0A);
        }
    } else {
        /* part load: the idle flag's hysteresis on the P-jumps first */
        _Bool pl = TST(lv_pl, 0) || TST(lv_pl, 1);

        if (pl || (TST(ctl, 8) && TST(lv_cdn_diag_maf_dif_ch_int, 14))) {
            if (!(TST(ctl, 8) && TST(lv_cdn_diag_maf_dif_ch_int, 14))) {
                _putbit(1, ctl, 8);
                B(0x26) = B(0x22);
            } else if ((unsigned char)(B(0x22) - B(0x26)) >= c_lam_sum_p_is) {
                _putbit(0, ctl, 8);
            }
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__ti_lam), n_32);
            Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf__ti_lam), ZS_U8(lv_iga_cc2b));
            if (TST(ctl2, 10)) {
                unsigned long d;

                W(0x2E) = TST(lv_conf_mis, 10) ? Get_IP_Word_3D_Table(CAL_AT(ip_t_lam_dly_neg_at__n__maf))
                                               : Get_IP_Word_3D_Table(CAL_AT(ip_t_lam_dly_neg__n__maf));
                d = dly(bank, W(0x2E));
                W(0x2C) = U16SAT(d);
                if (TST(ctl2, 9)) {
                    B(0x34) = (W(0x2C) >> 9) + 1;
                    W(0x32) = W(0x48);
                } else {
                    W(0x2A) = TST(lv_conf_mis, 10) ? Get_IP_Word_3D_Table(CAL_AT(ip_t_lam_dly_pos_at__n__maf))
                                                   : Get_IP_Word_3D_Table(CAL_AT(ip_t_lam_dly_pos__n__maf));
                    if (W(0x2C) == 0) {
                        unsigned long e = (unsigned long)W(0x2A) - d;

                        W(0x28) = U16SAT(e);
                    } else {
                        W(0x28) = W(0x2A);
                    }
                    B(0x34) = (W(0x28) >> 9) + 1;
                    W(0x30) = W(0x48);
                }
            }
            ph = B(0x34);
            if (ph == 0) {
                if (!TST(ctl2, 9)) {
                    r7 = STEP(Get_IP_Byte_3D_Table(CAL_AT(ip_lam_neg_i__n__maf)), c_lam_fac_i);
                    SW(0x40) = Sat_Sub_S16_Min(SW(0x40), r7);
                } else {
                    r7 = STEP(Get_IP_Byte_3D_Table(CAL_AT(ip_lam_pos_i__n__maf)), c_lam_fac_i);
                    W(0x40) = Sat_Add_U16(r7, W(0x40));
                }
            } else if (ph == 1) {
                if (!TST(ctl2, 9)) {
                    r7 = STEP(Get_IP_Byte_3D_Table(CAL_AT(ip_lam_neg_p__n__maf)), c_lam_fac_p);
                    SW(0x40) = Sat_Sub_S16_Min(SW(0x40), r7);
                } else {
                    r7 = STEP(Get_IP_Byte_3D_Table(CAL_AT(ip_lam_pos_p__n__maf)), c_lam_fac_p);
                    W(0x40) = Sat_Add_U16(r7, W(0x40));
                }
            } else {
                W(0x40) = W(0x0A);
            }
        }
    }
    /* fuel cut-off's purge offset, or the diagnosis' value */
    if (TST(lv_fcut_fast, 6) && !TST(ctl, 14)) {
        if (!TST(lv_cam_ad_di_ivvt, 9))
            r7 = ti_lam_cp_1;
        SW(0x40) = Sat_Add_S16(SW(0x40), r7);
    } else if (TST(lv_act_diagcps, 4) && flow_sp_cps == 0 && !TST(lv_cam_ad_di_ivvt, 9)) {
        SW(0x40) = lam_mv_1_diagcp;
        _putbit(0, lv_act_diagcps, 4);
    }
    _putbit(TST(lv_fcut_fast, 6), ctl, 14);
    /* the time at a limit */
    if (TST(ctl, 2) || TST(ctl, 3)) {
        if (W(0x36) >= c_t_dly_lam_lim_vls_diag * 10U)
            _putbit(1, ctl, 4);
        else
            W(0x36)++;
    } else {
        W(0x36) = 0;
        _putbit(0, ctl, 4);
    }
    if (SW(0x40) >= SW(0x14)) {
        W(0x40) = W(0x14);
        _putbit(1, ctl, 3);
    } else if (SW(0x40) <= SW(0x12)) {
        W(0x40) = W(0x12);
        _putbit(1, ctl, 2);
    } else {
        _putbit(0, ctl, 3);
        _putbit(0, ctl, 2);
    }
    /* at a limit with the purge idle: the cycles until it closes */
    if (TST(ctl, 4) && (cp_state == 1 || cp_state == 0) && cp_tra_state == 0) {
        if (W(0x38) >= c_lam_cycnr_cps_close * 10U)
            _putbit(1, ctl, 15);
        else
            W(0x38)++;
    } else {
        W(0x38) = 0;
        _putbit(0, ctl, 15);
    }
    if (B(0x34) == 1) {
        SW(0x42) = (SW(0x40) >> 1) + (SW(0x0C) >> 1);
        W(0x0C) = W(0x40);
        B(0x22)++;
    }
    if (!TST(lv_cam_ad_di_ivvt, 9) && !TST(lv_cp_set_close, 4) &&
        (unsigned char)(B(0x22) - B(0x23)) >= c_lam_sum_p_lam_mv)
        _putbit(1, lv_cp_set_close, 4);
    SW(0x44) = Interp_S16(SW(0x44), SW(0x42), (unsigned)c_lam_mv_lpf_crlc << 8);
}

void _near Set_lv_cp_set_close(unsigned bank)
{
    W(0x40) = 0;
    W(0x42) = 0;
    W(0x44) = 0;
    W(0x28) = 0;
    W(0x2C) = 0;
    B(0x34) = 0;
    B(0x23) = B(0x22);
    if (!TST(lv_cam_ad_di_ivvt, 9))
        _putbit(0, lv_cp_set_close, 4);
    _putbit(0, ctl, 8);
}
