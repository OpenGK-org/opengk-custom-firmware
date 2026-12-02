/*
 * Wall-film compensation of valve-overlap changes: the fast and slow
 * wall-film targets over the overlap (4-stage delays each), their
 * difference while the overlap rises (lv_carb_err bit 5) or falls, scaled
 * by the coolant, fade-out and base-injection factors and filtered into
 * ti_add_wf_vo. Replaces ti_vo.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Fac_WF_VO_Fdout_B95A(void) __asm__("CALC_FAC_WF_VO_FDOUT_B95A");
void Calc_Fac_WF_VO(void) __asm__("CALC_FAC_WF_VO");
void WallFilm_VO_Comp(void) __asm__("WALLFILM_VO_COMP");
void Calc_FAC_WF_VO_Fdout(void) __asm__("CALC_FAC_WF_VO_FDOUT");
unsigned Abs_S16_Simple(int x) __asm__("ABS_S16_SIMPLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define carb lv_carb_err
#define FAST ((unsigned *)vo_fast_wf_z0__addr)     /* z0..z3 */
#define SLOW ((unsigned *)vo_slow_wf_z0__addr)
#define prev ZS_U16(vo_prev_wf)
#define dif ZS_S16(ti_dif_vo_wf)
#define tib_acc ZS_U32(tib_int_vo_lo)
#define fb ZS_S32(ti_vo_fb_lo)
#define acc ZS_S32(ti_vo_acc_lo)
#define IP_FAST IP3D(0x48A8)
#define IP_SLOW IP3D(0x48B4)

static void clear_delays(void)
{
    unsigned i;

    for (i = 0; i < 4; i++) {
        FAST[i] = 0;
        SLOW[i] = 0;
    }
}

void Calc_Fac_WF_VO_Fdout_B95A(void)
{
    fac_wf_vo_fdout = 0x80;
    _putbit(0, carb, 6);
    clear_delays();
}

void Calc_Fac_WF_VO(void)
{
    fac_tco_st_cor_wf_pos_vo = Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x4880), tco_st);
    fac_tco_st_cor_wf_neg_vo = Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x4888), tco_st);
}

void WallFilm_VO_Comp(void)
{
    unsigned fast, slow, f, i;
    int cor, hi;

    if (tco > c_tco_vo_cor_thd || fac_wf_vo_fdout == 0)
        return;
    if (!TST(lv_pl, 9)) {
        _putbit(0, carb, 6);
        clear_delays();
        return;
    }
    if (lc_wf_vo_cor_ena_global == 0 && !TST(lv_cdn_diag_maf_dif_ch_int, 14))
        return;

    /* the overlap's direction, with hysteresis */
    if (vo > prev) {
        if (vo - prev > c_vo_chg_hys)
            _putbit(1, carb, 5);
    } else if (prev - vo >= c_vo_chg_hys) {
        _putbit(0, carb, 5);
    }
    prev = vo;

    if (!TST(carb, 6)) {
        _putbit(1, carb, 6);
        f = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_FAST, vo_1, n_32) + 0x8000U;
        for (i = 4; i-- != 0;)
            FAST[i] = f;
        f = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_SLOW, vo_1, n_32) + 0x8000U;
        for (i = 4; i-- != 0;)
            SLOW[i] = f;
    }
    slow = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_SLOW, vo_1, n_32) + 0x8000U;
    fast = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP_FAST, vo_1, n_32) + 0x8000U;
    dif = TST(carb, 5) ? Sat_Sub_S16((int)FAST[3], (int)fast) >> 2 : Sat_Sub_S16((int)SLOW[3], (int)slow) >> 2;
    for (i = 3; i != 0; i--)
        SLOW[i] = SLOW[i - 1];
    SLOW[0] = slow;
    for (i = 3; i != 0; i--)
        FAST[i] = FAST[i - 1];
    FAST[0] = fast;
    ti_dif_wf_vo_post_thd = Abs_S16_Simple(dif) < c_ti_dif_wf_vo_thd ? 0 : dif;

    if (!TST(lv_pl, 2))
        tib_acc = Sat_Add_U32(tib_acc, tib);
    tib_int = (unsigned)(tib_acc >> 9);
    fac_tib_cor = Get_IP_Word_2D_Table_DWord_YWord(IP2D(0x48C0), tib);

    {
        unsigned fac = TST(carb, 5) ? fac_tco_st_cor_wf_pos_vo : fac_tco_st_cor_wf_neg_vo;
        unsigned fil = TST(carb, 5) ? c_fil_wf_pos_vo : c_fil_wf_neg_vo;
        long a;

        cor = Mul_Q15_Sat_Signed(Mul_S16_Q9_Sat(MulDiv_S16_Sat(ti_dif_wf_vo_post_thd, fac, 0x200),
                                                fac_wf_vo_fdout),
                                 fac_tib_cor);
        ti_dif_wf_vo_cor = cor;
        a = MulDiv_S16_PSW(fb >> 8, 0x100 - fil);
        acc = Sat_Add_S32(Mul_S16_S32(cor, fil << 8), a);
        fb = acc;
    }
    hi = (int)(acc >> 16);
    ti_add_wf_vo = Abs_S16_Simple(hi) < c_ti_wf_vo_thd ? 0 : hi;
}

void Calc_FAC_WF_VO_Fdout(void)
{
    if (lc_tib_int_fdout_ena == 0)
        fac_wf_vo_fdout = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(0x489C), tco, tib);
    else
        fac_wf_vo_fdout = Get_IP_Byte_3D_Table_DWord_XByte_YWord(IP3D(0x4890), tib_int, tco_st);
}
