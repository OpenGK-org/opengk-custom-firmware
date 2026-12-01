/*
 * Steady-state detection (dynamic watch) and the lambda controller's
 * delay PI terms and dynamic flag. Replaces dyw.a66.
 *
 * Calc_Lam_Dly_PI and ClrBits_Dfd6a_afc are near (lam_dly.a66 calls them
 * with CALLA) and take the lambda bank structure (lam_dly.a66 documents
 * it). The flag bits are written with _putbit (BSET/BCLR), as in the
 * assembly: compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_Dc744_92e(void) __asm__("RESET_DC744_92E");
void _near Calc_Lam_Dly_PI(unsigned char *b) __asm__("CALC_LAM_DLY_PI");
void _near ClrBits_Dfd6a_afc(unsigned char *b) __asm__("CLRBITS_DFD6A_AFC");
void Calc_DynWatch_DYW(void) __asm__("CALC_DYNWATCH_DYW");
void Calc_Lam_MV_Dyw(void) __asm__("CALC_LAM_MV_DYW");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define W(p, o) (*(unsigned *)((p) + (o)))
#define SW(p, o) (*(int *)((p) + (o)))
#define lam_c744 ZS_U16(lv_lam_c744)
#define ctl2 state_lam_ctl2
#define di_ivvt lv_cam_ad_di_ivvt

void Reset_Dc744_92e(void)
{
    lam_c744 = 0;
    _putbit(0, di_ivvt, 6);
}

/* the delay axis at the bank's voltage difference (word 4EH) */
static void dly_axis(unsigned char *b)
{
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_vls_dif_dly_ip_t_dly_x), W(b, 0x4E) + 0x3FF);
}

/* Once the air mass integrated since the switch (word 4CH) passed its
   minimum (the post-cut one under bit 2 of state_lam_ctl2): the voltage
   set point's difference to the bank's (4EH), the P term (50H) inside
   the air-mass and speed window, and the I term (long 52H, its high word
   limited) inside the I window; when the difference is not above 0
   (and bit 9 of lv_cam_ad_di_ivvt is clear) the adaptation counter
   lv_lam_c744 counts and sets bit 6 past its threshold. Before that the
   air mass integrates. */
void _near Calc_Lam_Dly_PI(unsigned char *b)
{
    unsigned maf, f;
    int t;
    long *li = (long *)(b + 0x52);

    if (!(TST(ctl2, 2) ? W(b, 0x4C) > c_maf_int_min_dly_puc : W(b, 0x4C) > c_maf_int_min_dly)) {
        W(b, 0x4C) = Add_r12_r13_Return_r4(W(b, 0x4C), Mul_U16_Hi(maf_kgh, 0x7FF));
        return;
    }
    _putbit(1, ctl2, 0);
    maf = maf_word;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_ip_vls_sp_dly), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_maf_ip_vls_sp_dly), ZS_U8(lv_iga_cc2b));
    W(b, 0x4E) = Get_IP_Word_3D_Table(CAL_AT(ip_vls_sp_dly__n__maf)) - W(b, 0x96);
    if (maf > c_maf_lam_dly_p_min && maf < c_maf_lam_dly_p_max &&
        n_32 > c_n_lam_dly_p_min && n_32 < c_n_lam_dly_p_max) {
        dly_axis(b);
        t = (int)(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_p__vls_dif_dly)) - 0x8000U);
        Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh_ip_fac_dly_p), maf_kgh);
        f = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_dly_p__maf_kgh));
        SW(b, 0x50) = Mul_S16_Hi(t, f * b[0x56]);
    } else {
        SW(b, 0x50) = 0;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_maf_lam_dly_xxx), n_32);
    if (Get_IP_Word_2D_Table(CAL_AT(ip_maf_lam_dly_i_min__n)) >= maf ||
        Get_IP_Word_2D_Table(CAL_AT(ip_maf_lam_dly_i_max__n)) <= maf)
        return;
    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh_ip_crlc_dly_i), maf_kgh);
    f = Get_IP_Byte_2D_Table(CAL_AT(ip_crlc_dly_i__maf_kgh));
    dly_axis(b);
    t = (int)(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_i__vls_dif_dly)) - 0x8000U);
    *li = Sat_Add_S32(*li, Mul_S16_S32(t, f << 8));
    SW(b, 0x54) = Clamp_S16(SW(b, 0x54), c_t_dly_i_min, c_t_dly_i_max);
    if (SW(b, 0x4E) <= 0 && !TST(di_ivvt, 9)) {
        lam_c744++;
        if (lam_c744 > c_t_sum_t_dly_ad_done)
            _putbit(1, di_ivvt, 6);
    }
}

void _near ClrBits_Dfd6a_afc(unsigned char *b)
{
    SW(b, 0x50) = 0;
    _putbit(0, ctl2, 0);
    _putbit(0, ctl2, 3);
}

/* Bit 8 of lv_cam_ad_di_ivvt: n and the air mass near their filtered
   means (a mean that strays is set to the value). While steady, the air
   mass integrates and a delay counts (to FFh) until either passes its
   threshold; the bit is then cleared for the call. */
void Calc_DynWatch_DYW(void)
{
    if (!TST(obd_sf, 13)) {
        n_mmv_dyw = n_C93C;
        maf_mmv_dyw = maf_word;
        return;
    }
    n_mmv_dyw = Interp_U16(n_mmv_dyw, n_C93C, c_n_crlc_dyw);
    if (Abs_Diff_U16(n_C93C, n_mmv_dyw) < c_n_dyw) {
        _putbit(1, di_ivvt, 8);
    } else {
        n_mmv_dyw = n_C93C;
        _putbit(0, di_ivvt, 8);
    }
    maf_mmv_dyw = Interp_U16(maf_mmv_dyw, maf_word, c_maf_crlc_dyw);
    if (Abs_Diff_U16(maf_word, maf_mmv_dyw) >= c_maf_dyw) {
        maf_mmv_dyw = maf_word;
        _putbit(0, di_ivvt, 8);
    }
    if (!TST(di_ivvt, 8)) {
        maf_int_dyw = 0;
        t_dly_n_maf_dyw = 0;
        return;
    }
    if (maf_int_dyw > c_maf_int_min_dyw || t_dly_n_maf_dyw > c_t_dly_n_maf_dyw)
        return;
    maf_int_dyw = Add_r12_r13_Return_r4(maf_int_dyw, Mul_U16_Hi(maf_kgh, 0x800));
    if (t_dly_n_maf_dyw < 0xFF)
        t_dly_n_maf_dyw++;
    _putbit(0, di_ivvt, 8);
}

/* bit 5 of state_lam_ctl: bank 1's controller output (word 0EH) moved
   less than c_lam_mv_dyw since the last call (kept in 3AH) */
void Calc_Lam_MV_Dyw(void)
{
    unsigned char *b = (unsigned char *)ZS_U16(p_lam_bank1);

    _putbit(Abs_Diff_S16(SW(b, 0x0E), SW(b, 0x3A)) < c_lam_mv_dyw, state_lam_ctl, 5);
    W(b, 0x3A) = W(b, 0x0E);
}
