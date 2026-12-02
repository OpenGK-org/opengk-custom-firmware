/*
 * Rear O2 sensor (bank 1): init, the signal voltage with its six-sample
 * gradient ring and the tracking upper/lower envelopes, and the readiness
 * check (lv_cam_ad_di_ivvt bit 10, diag_fd68). The signal code works
 * through p_lam_bank1, read once on entry as the assembly kept it in R7;
 * the init and readiness check use the structure's own names. Replaces
 * vls_down.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_Dfd68_050(void) __asm__("RESET_DFD68_050");
void Init_LS_Down(void) __asm__("INIT_LS_DOWN");
void Nop_b60cc(void) __asm__("NOP_B60CC");
void Calc_LS_Down_Sig(void) __asm__("CALC_LS_DOWN_SIG");
void LS_Down_ReadyCheck(void) __asm__("LS_DOWN_READYCHECK");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ctr ZS_U8(g_c244)

/* the bank structure's fields, at their byte offsets */
#define W(k)  (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define VLS     0x96    /* the signal, 10 bits */
#define VLS8    0x98    /* the same, 8 bits */
#define TOL     0x9A    /* the envelopes' midpoints: lower */
#define BOL     0x9C    /*   upper */
#define MAX     0x9E    /* upper envelope, x64 */
#define MIN     0xA0    /* lower envelope, x64 */
#define HYS     0xA2
#define GRD     0xA4    /* the mean gradient over the ring */
#define GRD_MIN 0xA6
#define ABS_MAX 0xA8
#define DLY     0xAA
#define LAST    0xAC
#define RING    0xAE    /* six gradients */
#define SUM     0xBA
#define IDX     0xBC    /* byte */

static void reset(void)
{
    _putbit(0, diag_fd68, 0);
    ctr = 0;
    _putbit(0, lv_cam_ad_di_ivvt, 10);
    lam_bank_1_ls_down_struct_ls_down_carrier = 0;
}

void Reset_Dfd68_050(void)
{
    reset();
    ZS_U16(g_f960) = 0;
}

void Init_LS_Down(void)
{
    unsigned char i;

    reset();
    lam_bank_1_ls_down_struct_vls_down_mmv_max = c_vls_down_ini_max << 6;
    lam_bank_1_ls_down_struct_vls_down_mmv_min = c_vls_down_ini_min << 6;
    lam_bank_1_ls_down_struct_vls_down_bol = c_vls_down_ini_max;
    lam_bank_1_ls_down_struct_vls_down_tol = c_vls_down_ini_min;
    lam_bank_1_ls_down_struct_vls_down_mmv_hys = c_vls_down_mmv_hys_min;
    ZS_U8(g_c808) = 0;
    ZS_U16(g_c806) = 0;
    lam_bank_1_ls_down_struct_drv1_vls_down_abs_max = 0;
    lam_bank_1_ls_down_struct_drv1_vls_down_mmv_min = 0;
    lam_bank_1_ls_down_struct_drv1_vls_down_mmv = 0;
    for (i = 0; i <= 5; i++)
        ((volatile unsigned *)0xC7FA)[i] = 0;
    ZS_U16(g_f960) = 1;
}

void Nop_b60cc(void)
{
}

/* the envelopes: each follows the signal fast outwards and slow inwards,
   then they are kept at least twice the hysteresis apart */
static void envelopes(unsigned bank)
{
    unsigned crlc, d;

    _putbit(1, diag_fd68, 2);
    crlc = W(VLS) < W(TOL) ? c_vls_down_crlc : c_vls_down_crlc_off;
    W(MIN) = Interp_U16(W(MIN), W(VLS) << 6, crlc);
    if (W(VLS) > W(BOL)) {
        W(GRD_MIN) = 0;
        crlc = c_vls_down_crlc;
    } else {
        if (SW(GRD) < SW(GRD_MIN))
            W(GRD_MIN) = W(GRD);
        crlc = c_vls_down_crlc_off;
    }
    W(MAX) = Interp_U16(W(MAX), W(VLS) << 6, crlc);
    W(HYS) = Read_MulDiv_MD(Abs_Diff_U16(W(MAX), W(MIN)), c_fac_vls_down_mmv_hys);
    W(HYS) = Clamp_U16(W(HYS), c_vls_down_mmv_hys_min, 0x3333);

    d = sub_r12_r13_rets_r4(W(MAX), W(MIN));
    if (d <= W(HYS) << 1) {
        unsigned mid;

        _putbit(1, diag_fd68, 1);
        mid = Add_r12_r13_Return_r4(W(MAX), W(MIN)) >> 7;
        W(TOL) = mid;
        W(BOL) = mid;
        W(MAX) = Add_r12_r13_Return_r4(W(BOL) << 6, W(HYS));
        W(MIN) = sub_r12_r13_rets_r4(W(TOL) << 6, W(HYS));
    } else {
        _putbit(0, diag_fd68, 1);
        W(BOL) = sub_r12_r13_rets_r4(W(MAX), W(HYS)) >> 6;
        W(TOL) = Add_r12_r13_Return_r4(W(MIN), W(HYS)) >> 6;
    }
}

void Calc_LS_Down_Sig(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned grd, *slot;
    unsigned char i;

    if (!TST(lv_err_com_resp_imob, 6))
        W(VLS) = ZS_U16(g_fa70) & 0x3FF;
    *(unsigned char *)(bank + VLS8) = W(VLS) >> 2;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || !TST(lv_pl, 9)) {
        W(GRD_MIN) = 0;
        return;
    }

    /* the gradient into the ring; its mean once the ring is full */
    grd = Sat_Sub_S16_v2(W(VLS), W(LAST)) << 6;
    W(LAST) = W(VLS);
    if (*(unsigned char *)(bank + IDX) > 5) {
        _putbit(1, diag_fd68, 3);
        *(unsigned char *)(bank + IDX) = 0;
    }
    slot = (unsigned *)(bank + RING) + *(unsigned char *)(bank + IDX);
    if (TST(diag_fd68, 3))
        W(SUM) -= *slot;
    *slot = grd;
    W(SUM) += grd;
    if (TST(diag_fd68, 3))
        SW(GRD) = SW(SUM) / 6;
    (*(unsigned char *)(bank + IDX))++;

    W(ABS_MAX) = 0;
    for (i = 0; i <= 5; i++) {
        unsigned a = Abs_S16_Simple(((int *)(bank + RING))[i]);

        if (a > W(ABS_MAX))
            W(ABS_MAX) = a;
    }

    if (TST(lv_pl, 2)) {
        /* after start: wait c_t_dly_puc_end_vls_down calls */
        W(DLY) = c_t_dly_puc_end_vls_down;
        _putbit(0, diag_fd68, 2);
        W(GRD_MIN) = 0;
    } else if (W(DLY) != 0) {
        W(DLY)--;
    } else {
        envelopes(bank);
    }
}

void LS_Down_ReadyCheck(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        _putbit(0, diag_fd68, 0);
        ctr = 0;
        _putbit(0, lv_cam_ad_di_ivvt, 10);
    } else if (TST(lv_pl, 9)) {
        if (ctr > 10)
            _putbit(1, lv_cam_ad_di_ivvt, 10);
        else
            ctr++;
    }
    if (TST(lv_cam_ad_di_ivvt, 10) && !(lam_bank_1_ls_down_struct_ls_down_carrier & 1)) {
        unsigned v = lam_bank_1_ls_down_struct_vls_down;

        if (v > c_vls_afr_ready || v < c_vls_afl_ready || temp_cat_word > c_temp_cat_down_ls_ready) {
            _putbit(1, diag_fd68, 0);
            lam_bank_1_ls_down_struct_ls_down_carrier |= 1;
        }
    }
    ZS_U16(g_f960) = (lam_bank_1_ls_down_struct_ls_down_carrier & 1) ? 0 : 1;
}
