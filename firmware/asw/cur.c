/*
 * Current-type O2 sensors, front (up) and rear (down), bank 1: the
 * response-time diagnosis and its init. The diagnosis steps a state in
 * the bank structure (p_lam_bank1, read once on entry as the assembly kept
 * it on its stack): 0 waits for a lean swing whose gradient lies between
 * the thresholds the signal's envelope gives, 1 switches the heating
 * current on, 2 evaluates the internal resistance from the current-on and
 * -off voltages and filters the sensor temperature it maps to. The two
 * sensors run the same code on their own fields, bits and calibration
 * (response() below, inlined for each with its side constant).
 *
 * With lv_cam_ad_di_ivvt bit 9 set the voltages aren't read from RAM:
 * the assembly used whatever R8/R9 its caller (cat_ls.a66) held, so the C
 * entries take them there (c166_regparam; R8/R9 are still restored for
 * the caller). Replaces cur.a66. Callers read no other registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

/* the bank structure's fields, at their byte offsets */
#define W(k)  (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k)  (*(unsigned char *)(bank + (k)))

/* up or down: the field, bit or calibration of the side */
#define S(u, d) (dn ? (d) : (u))

#define SIG    S(0x6A, 0x96)    /* the signal */
#define LO     S(0x72, 0x9A)    /* lean threshold */
#define HI     S(0x74, 0x9C)    /* rich threshold */
#define MAXE   S(0x76, 0x9E)    /* upper envelope, x64 */
#define MINE   S(0x78, 0xA0)    /* lower envelope, x64 */
#define GRD    S(0x7C, 0xA4)    /* the gradient */
#define GMIN   S(0x7E, 0xA6)
#define ABSV   S(0x80, 0xA8)
#define ST     S(0xC0, 0xE0)    /* the diagnosis state */
#define FABS   S(0xC2, 0xE2)    /* byte */
#define FMMV   S(0xC3, 0xE3)    /* byte */
#define CYC    S(0xC4, 0xE6)
#define RLS    S(0xC6, 0xE8)
#define RES    S(0xC8, 0xEA)    /* the resistance */
#define RESP   S(0xCA, 0xEC)    /*   the last one */
#define CTR    S(0xCC, 0xEE)    /* time since the last evaluation */
#define THMAX  S(0xCE, 0xF0)
#define THMIN  S(0xD0, 0xF2)
/* the temperatures: ttip_ls_*_mes, _mes_tol and _mes_bol, the last two
   filtered (_mes_tol_mmv, _mes_bol_mmv) and those before the filter step */
#define TMES   S(0xD2, 0xF4)
#define TTOL   S(0xD4, 0xF6)
#define TBOL   S(0xD6, 0xF8)
#define TOLM   S(0xD8, 0xFA)
#define TOLM_P S(0xDA, 0xFC)
#define BOLM   S(0xDC, 0xFE)
#define BOLM_P S(0xDE, 0x100)
#define TMR    S(0x102, 0x104)  /* the current-off time */

/* ls_down_cur_carrier's bits: up 6-10, down 11-15 */
#define F_OK   S(6, 11)
#define F_IDLE S(7, 12)
#define F_RNG  S(8, 13)
#define F_CHK  S(9, 14)
#define F_ON   S(10, 15)

#define fd68 ls_down_cur_carrier

static void response(const int dn, unsigned r8, unsigned r9, unsigned bank, _Bool off)
    __attribute__((always_inline));

static inline void response(const int dn, unsigned r8, unsigned r9, unsigned bank, _Bool off)
{
    if (off)
        goto off;
    if (W(TMR) != 0)
        W(TMR)--;
    if (W(CTR) < 0xFFFF)
        W(CTR)++;
    switch (W(ST)) {
    case 0:
        if (dn ? TST(fd68, 1) : TST(state_lam_ctl2, 12)) {
            if (W(TMR) != 0)
                return;
            _putbit(1, fd68, F_OK);
            _putbit(0, fd68, F_IDLE);
            W(ST) = 1;
            return;
        }
        if (W(SIG) >= W(LO)) {
            if (W(SIG) <= W(HI))
                return;
            _putbit(0, fd68, F_CHK);
            _putbit(0, fd68, F_RNG);
            if (W(TMR) != 0)
                return;
            _putbit(0, fd68, F_IDLE);
            return;
        }
        if (dn)
            B(0xE4) = B(0x6F);
        if (TST(fd68, F_IDLE))
            return;
        if (W(0x70) >= S(c_ctr_vls_afl_cyc_r_up_ls, c_ctr_vls_afl_cyc_r_down_ls)) {
            if (dn) {
                Get_IP_Byte_Y_Axis(CAL_AT(ldpm_t_vls_cyc_afl_hld_down), B(0xE4));
                B(FMMV) = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_t_drv1_vls_down_mmv));
                B(FABS) = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_t_drv1_vls_down_abs));
            } else {
                Get_IP_Byte_Y_Axis(CAL_AT(ldpm_t_vls_cyc_afl_hld), B(0x6F));
                B(FMMV) = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_t_drv1_vls_up_mmv));
                B(FABS) = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_t_drv1_vls_up_abs));
            }
        } else {
            B(FMMV) = 4;
            B(FABS) = 0x10;
        }
        {
            unsigned d = Mul_Frac_Sat_x2(Sat_Sub_U16(W(MAXE), W(MINE)),
                                         S(c_fac_stk_drv1_vls_up_mmv, c_fac_stk_drv1_vls_down_mmv));
            int m;

            SW(THMAX) = MulDiv_Round_S16(d, S(c_drv1_vls_up_mmv_thd_max, c_drv1_vls_down_mmv_thd_max), 0x3333);
            SW(THMIN) = MulDiv_Round_S16(Mul_Frac_U16_Sat(d, (unsigned)B(FMMV) << 6),
                                         S(c_drv1_vls_up_mmv_thd_min, c_drv1_vls_down_mmv_thd_min), 0x3333);
            m = Read_MD_Signed(SW(GMIN), S(c_fac_drv1_vls_up_mmv_min, c_fac_drv1_vls_down_mmv_min));
            if (m > SW(THMIN))
                SW(THMIN) = m;
        }
        if (!TST(fd68, F_CHK) && SW(GRD) >= SW(THMIN)) {
            unsigned x;

            _putbit(1, fd68, F_CHK);
            x = Sat_Add_U16_FFFF(W(MINE), S(c_vls_mmv_min_rng_tol_ls_up, c_vls_mmv_min_rng_tol_ls_down));
            if ((W(SIG) << 6) > x) {
                _putbit(0, fd68, F_RNG);
            } else {
                x = Sat_Sub_U16(W(MINE), S(c_vls_mmv_min_rng_bol_ls_up, c_vls_mmv_min_rng_bol_ls_down));
                _putbit((W(SIG) << 6) >= x, fd68, F_RNG);
            }
        }
        if (!TST(fd68, F_RNG))
            return;
        if (SW(GRD) < SW(THMIN) || SW(GRD) > SW(THMAX))
            return;
        if (W(ABSV) > Mul_Frac_U16_Sat(S(c_drv1_vls_up_abs_max, c_drv1_vls_down_abs_max), (unsigned)B(FABS) << 4))
            return;
        _putbit(1, fd68, F_OK);
        W(ST) = 1;
        return;

    case 1:
        W(TMR) = S(c_t_cur_off_ls_up, c_t_cur_off_ls_down);
        _putbit(0, fd68, F_OK);
        _putbit(1, fd68, F_IDLE);
        if (!TST(lv_cam_ad_di_ivvt, 9)) {
            if (dn) {
                ZS_U8(t_cur_on_ls_down) = c_t_cur_on_ls_down;
                ZS_U8(t_cur_dly_ls_down) = c_t_cur_dly_ls_down;
            } else {
                ZS_U8(t_cur_on_ls_up) = c_t_cur_on_ls_up;
                ZS_U8(t_cur_dly_ls_up) = c_t_cur_dly_ls_up;
            }
        }
        if (S(c_t_cur_on_ls_up, c_t_cur_on_ls_down) > 0) {
            _putbit(1, lv_err_com_resp_imob, S(5, 6));
            if (dn)
                ZS_U8(state_cur_ls_down) = 0;
            else
                ZS_U8(state_cur_ls_up) = 0;
            _putbit(1, fd68, F_ON);
            W(ST) = 2;
        } else {
            W(ST) = 0;
        }
        return;

    case 2:
        if (TST(lv_err_com_resp_imob, S(5, 6)))
            return;
        _putbit(0, fd68, F_ON);
        if (!TST(lv_cam_ad_di_ivvt, 9)) {
            r8 = dn ? ZS_U16(vls_cur_on_vls_down_1) : ZS_U16(vls_cur_on_vls_up_1);
            r9 = dn ? ZS_U16(vls_cur_off_vls_down_1) : ZS_U16(vls_cur_off_vls_up_1);
        }
        if (dn ? r8 >= r9 : r8 > r9) {
            unsigned dv = r8 - r9;
            unsigned x = Sat_Sub_U16(0x3DB, Sat_Add_U16_FFFF(r8, Mul_Shift_U16_Sat32(dv, 0x7B9, 14)));

            W(RES) = multipied_r12_r13_UGT_r14_rets_r4(0x15E0, dv, x);
        } else {
            W(RES) = 0;
        }
        if (S(lc_inh_r_up_ls_vld, lc_inh_r_down_ls_vld) == 0) {
            unsigned r, k;

#define TTIP(x) (dn ? (Get_IP_Word_Y_Axis(CAL_AT(ldp_r_down_ls_ip_ttip_ls_down), (x)), \
                       Get_IP_Word_2D_Table(CAL_AT(ip_ttip_ls_down)))                  \
                    : (Get_IP_Word_Y_Axis(CAL_AT(ldp_r_up_ls_ip_ttip_ls_up), (x)),     \
                       Get_IP_Word_2D_Table(CAL_AT(ip_ttip_ls_up))))
            W(TMES) = TTIP(W(RES));
            r = Read_MulDiv_MD(W(RES), (unsigned char)(0xFF - S(c_fac_err_neg_r_up_ls, c_fac_err_neg_r_down_ls)));
            W(TTOL) = TTIP(r);
            r = Mul_Frac_Sat_x2(W(RES),
                                (unsigned char)((S(c_fac_err_pos_r_up_ls, c_fac_err_pos_r_down_ls) + 0xFFU) / 2U));
            W(TBOL) = TTIP(r);
#undef TTIP
            if (W(RES) >= W(RESP))
                k = S(c_crlc_ttip_fall_r_up_ls, c_crlc_ttip_fall_r_down_ls);
            else
                k = S(c_crlc_ttip_rise_r_up_ls, c_crlc_ttip_rise_r_down_ls);
            r = Read_MulDiv_MD(W(CTR), (unsigned char)k);
            W(TOLM_P) = W(TOLM);
            W(BOLM_P) = W(BOLM);
            if (r > 0x63) {
                W(TOLM) = W(TTOL);
                W(BOLM) = W(TBOL);
            } else {
                unsigned f = (r << 8) / 100U;

                SW(TOLM) = Interp_S16(SW(TOLM), SW(TTOL), f << 8);
                SW(BOLM) = Interp_S16(SW(BOLM), SW(TBOL), f << 8);
            }
            if (SW(TMES) > SW(TOLM) || SW(TMES) < SW(BOLM)) {
                W(TOLM) = W(TOLM_P);
                W(BOLM) = W(BOLM_P);
            } else {
                W(RLS) = W(RES);
                W(CYC)++;
                W(CTR) = 0;
            }
            W(RESP) = W(RES);
        } else {
            W(RLS) = W(RES);
            W(CYC)++;
        }
        W(ST) = 0;
        return;

    default:
        _putbit(1, fd68, F_IDLE);
        _putbit(0, fd68, F_CHK);
        _putbit(0, fd68, F_RNG);
        _putbit(0, fd68, F_ON);
        _putbit(0, fd68, F_OK);
        W(ST) = 0;
        return;
    }

off:
    W(TMR) = S(c_t_cur_off_ls_up, c_t_cur_off_ls_down);
    W(CTR) = 0xFFFF;
    _putbit(1, fd68, F_IDLE);
    _putbit(0, fd68, F_CHK);
    _putbit(0, fd68, F_RNG);
    _putbit(0, fd68, F_ON);
    _putbit(0, fd68, F_OK);
    if (!TST(lv_cam_ad_di_ivvt, 9)) {
        if (dn) {
            ZS_U8(t_cur_on_ls_down) = 0;
            ZS_U8(t_cur_dly_ls_down) = 0;
        } else {
            ZS_U8(t_cur_on_ls_up) = 0;
            ZS_U8(t_cur_dly_ls_up) = 0;
        }
    }
    W(ST) = 0;
}

void Diag_LS_Up_Response(unsigned r8 __attribute__((c166_regparam("R8"))),
                         unsigned r9 __attribute__((c166_regparam("R9"))))
{
    unsigned bank = ZS_U16(p_lam_bank1);
    _Bool off = TST(lv_cdn_diag_maf_dif_ch_int, 11) || !TST(lv_pl, 9) || TST(lv_inh_int_puc_1, 7) ||
                TST(lv_pl, 2) || W(0x78) >= W(0x76) || ZS_U16(maf_kgh) >= c_maf_kgh_r_up_ls ||
                TST(lv_cam_ad_di_ivvt, 9) ||
                (TST(lv_lam_lim_1_err, 11) && ZS_U16(teg_dyn) <= c_temp_cur_on_ls_up) ||
                lsh_up_bank_1_state_lsh_up != 4;

    response(0, r8, r9, bank, off);
}

void Diag_LS_Down_Response(unsigned r8 __attribute__((c166_regparam("R8"))),
                           unsigned r9 __attribute__((c166_regparam("R9"))))
{
    unsigned bank = ZS_U16(p_lam_bank1);
    _Bool off = TST(lv_cdn_diag_maf_dif_ch_int, 11) || !TST(lv_pl, 9) || TST(lv_inh_int_puc_1, 8) ||
                !TST(ls_down_cur_carrier, 2) || ZS_U16(maf_kgh) >= c_maf_kgh_r_down_ls || W(0xA0) >= W(0x9E) ||
                W(0x106) != 4 ||
                (ZS_U16(temp_cat_word) <= c_temp_cur_on_ls_down &&
                 (TST(lv_cam_ad_di_ivvt, 9) || TST(lv_lam_lim_1_err, 12)));

    response(1, r8, r9, bank, off);
}

void Calc_LS_Cur_Up(void)
{
    lam_bank_1_ls_cur_struct_ls_cur_carrier = 0;
    ZS_U8(t_cur_dly_ls_up) = c_t_cur_dly_ls_up;
    ZS_U8(t_cur_on_ls_up) = c_t_cur_on_ls_up;
    ZS_U16(lam_bank_1_ls_cur_struct_t_cur_off_ls_up) = c_t_cur_off_ls_up;
    ZS_U16(lam_bank_1_ls_cur_struct_state_r_up_ls) = 0;
    lam_bank_1_ls_cur_struct_drv1_vls_up_mmv_thd_min = 0;
    lam_bank_1_ls_cur_struct_drv1_vls_up_mmv_thd_max = 0;
    lam_bank_1_ls_cur_struct_ctr_cycnr_r_up_ls = 0;
    ZS_U16(lam_bank_1_ls_cur_struct_ttip_ls_up_mes_bol_mmv_prev) = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_up_mes_bol_mmv = 0;
    ZS_U16(lam_bank_1_ls_cur_struct_ttip_ls_up_mes_tol_mmv_prev) = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_up_mes_tol_mmv = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_up_mes_bol = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_up_mes_tol = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_up_mes = 0;
    lam_bank_1_ls_cur_struct_fac_t_drv1_vls_up_mmv = 0;
    lam_bank_1_ls_cur_struct_fac_t_drv1_vls_up_abs = 0;
    lam_bank_1_ls_cur_struct_t_sample_r_up_ls = 0xFFFF;
    ZS_U16(lam_bank_1_ls_cur_struct_r_up_ls_mes_prev) = 0xFFFF;
    lam_bank_1_ls_cur_struct_r_up_ls_mes = 0xFFFF;
    lam_bank_1_ls_cur_struct_r_up_ls = 0xFFFF;
}

void Calc_LS_Cur_Up_2(void)
{
    Calc_LS_Cur_Up();
}

void Calc_LS_Cur_Down(void)
{
    lam_bank_1_ls_cur_struct_ls_cur_carrier = 0;
    ZS_U8(t_cur_dly_ls_down) = c_t_cur_dly_ls_down;
    ZS_U8(t_cur_on_ls_down) = c_t_cur_on_ls_down;
    ZS_U16(lam_bank_1_ls_cur_struct_t_cur_off_ls_down) = c_t_cur_off_ls_down;
    ZS_U16(lam_bank_1_ls_cur_struct_state_r_down_ls) = 0;
    lam_bank_1_ls_cur_struct_drv1_vls_down_mmv_thd_min = 0;
    lam_bank_1_ls_cur_struct_drv1_vls_down_mmv_thd_max = 0;
    lam_bank_1_ls_cur_struct_ctr_cycnr_r_down_ls = 0;
    ZS_U16(lam_bank_1_ls_cur_struct_ttip_ls_down_mes_bol_mmv_prev) = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_down_mes_bol_mmv = 0;
    ZS_U16(lam_bank_1_ls_cur_struct_ttip_ls_down_mes_tol_mmv_prev) = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_down_mes_tol_mmv = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_down_mes_bol = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_down_mes_tol = 0;
    lam_bank_1_ls_cur_struct_ttip_ls_down_mes = 0;
    lam_bank_1_ls_cur_struct_fac_t_drv1_vls_down_mmv = 0;
    lam_bank_1_ls_cur_struct_fac_t_drv1_vls_down_abs = 0;
    lam_bank_1_ls_cur_struct_t_sample_r_down_ls = 0xFFFF;
    ZS_U16(lam_bank_1_ls_cur_struct_r_down_ls_mes_prev) = 0xFFFF;
    lam_bank_1_ls_cur_struct_r_down_ls_mes = 0xFFFF;
    lam_bank_1_ls_cur_struct_r_down_ls = 0xFFFF;
}

void Calc_LS_Cur_Down_2(void)
{
    Calc_LS_Cur_Down();
}
