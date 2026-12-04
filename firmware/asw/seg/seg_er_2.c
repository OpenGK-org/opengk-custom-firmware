/*
 * Engine roughness from the segment times: the segment time's correction
 * per segment, the derivatives (drv0 from t4-t5, drv1, drv2 filtered),
 * er_av against its threshold (by speed and air mass, AT/MT, the
 * adaptation and the cylinder factor), the misfire counters; the
 * detection's fade-out conditions (the segment time invalid, an air mass
 * step, the ignition angle spread between cylinders, the cold start, the
 * minimum air mass) and the cylinder's off counter; the threshold's
 * adaptation (the segment time corrections, fac_thd_ad_er); the
 * combustion diagnosis sum (er_igc_dur_iv_sum).
 *
 * Mul_Div_S16 is a MUL and a DIVL; the assembly kept DIVL's result on
 * overflow, which _div32 keeps (one DIVL). Near: seg_er.c calls the
 * functions with CALLA. Callers read nothing afterwards (tools/callers.py:
 * the RH1 it lists after Calc_ER_Av_Seg and Diag_IV_Misfire is
 * Calc_Mis_Rate_Err's, whose C doesn't read R1 on entry). Replaces
 * seg_er_2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

typedef unsigned char u8;

int _near Mul_Div_S16(int a, int b, int c) __asm__("MUL_DIV_S16");
unsigned _near RetC_0_ae0(void) __asm__("RETC_0_AE0");
void _near Advance_Buffer_2(unsigned *p, unsigned n, unsigned x) __asm__("ADVANCE_BUFFER_2");
void _near Calc_IV_Off_ER(void) __asm__("CALC_IV_OFF_ER");
void _near Calc_ER_Thd_Adapt_2(void) __asm__("CALC_ER_THD_ADAPT_2");
void _near Calc_Mis_Detect_Cond(void) __asm__("CALC_MIS_DETECT_COND");
void _near Calc_ER_Av_Seg(void) __asm__("CALC_ER_AV_SEG");
void _near Diag_IV_Misfire(void) __asm__("DIAG_IV_MISFIRE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define IGA  lv_iga_dif_max_er
#define ACT  lv_act_diagcps
#define CYL  ZS_U8(mis_er_cyl_bit)
#define SNAP ((u8 *)0xC3C2U)                    /* the ignition angles by segment */
#define SEGT ((unsigned *)0xD056U)              /* the segment times t0-t7 */
#define AT   TST(abs_def, 4)

int _near Mul_Div_S16(int a, int b, int c)
{
    return _div32(_mul32(a, b), c);
}

unsigned _near RetC_0_ae0(void)
{
    return 0;
}

/* the buffer shifted down a word, x in its last */
void _near Advance_Buffer_2(unsigned *p, unsigned n, unsigned x)
{
    do {
        p[0] = p[1];
        p++;
    } while (--n != 0);
    *p = x;
}

/* the segment time adaptation's window: part load, every cylinder on, in
   the speed band, drv1 small, no fault, the delay out */
void _near Calc_IV_Off_ER(void)
{
    if (TST(IGA, 3))
        return;
    if (TST(lv_pl, 2) && !TST(IGA, 2) && ZS_U8(iv_off_er) == 0x0F && n_32 < c_n_seg_t_ad_max_er &&
        n_32 > c_n_seg_t_ad_min_er && Abs_S16(drv1_er) < c_seg_t_ad_cor_drv1_max_er &&
        !TST(lv_er_carb_b4, 4) && !TST(lv_er_carb_b4, 6) && ZS_U8(g_c3b8) == 0) {
        _putbit(1, ACT, 14);
        return;
    }
    if (TST(ACT, 14))
        ZS_U8(g_c3b8) = c_t_seg_ad_dly;
    _putbit(0, ACT, 14);
    _putbit(1, IGA, 3);
}

/* the segment time corrections (0F81AH, three) filtered towards the
   measured deviations, limited (ACT bit 13); the adaptation factor down */
void _near Calc_ER_Thd_Adapt_2(void)
{
    unsigned k, d0;
    int lim, nlim, i;

    if (!TST(ACT, 14))
        return;
    k = c_seg_t_ad_crlc_er;
    d0 = Sat_Sub_S16_v2(seg_t_mes, ZS_U16(g_d066));
    lim = (int)(c_crk_dif_max_er << 6);
    nlim = (int)(0U - (unsigned)lim);           /* NEG */
    _putbit(0, ACT, 13);
    for (i = 1; i <= 3; i++) {
        int p = Mul_Div_S16(i, (int)d0, 4);
        int x = Sat_Sub_S16((int)Sat_Sub_S16_v2(((unsigned *)0xD066U)[i], ZS_U16(g_d066)), p);
        int *c = (int *)0xF81AU + (i - 1);

        x = Div_Q16_Round(Shl6_Sat_S16(x), ZS_U16(g_d066));
        x = Interp_S16(*c, x, k);
        if (x <= nlim) {
            _putbit(1, ACT, 13);
            x = nlim;
        } else if (x >= lim) {
            _putbit(1, ACT, 13);
            x = lim;
        }
        *c = x;
    }
    if (TST(IGA, 0))
        return;
    fac_thd_ad_er = Sat_Sub_U16(fac_thd_ad_er,
                                multipied_r12_r13_UGT_r14_rets_r4((unsigned)c_crk_dif_max_er << 2, k, 0xBFBA));
    if (fac_thd_ad_er == 0)
        _putbit(1, IGA, 0);
}

/* the misfire detection's fade-out conditions */
void _near Calc_Mis_Detect_Cond(void)
{
    unsigned lim;

    if (seg_t_mes == 0 || seg_t_mes == 0xFFFF)
        ZS_U8(mis_segt_inh) = 9;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf__thd_er), maf_word);
    lim = Get_IP_Word_2D_Table(CAL_AT(ip_maf_dif_max_er__maf));
    if (Abs_S16(maf_dif) > lim && ZS_U16(mis_maf_dif_dly) < c_maf_dif_dly_er)
        ZS_U16(mis_maf_dif_dly) = c_maf_dif_dly_er;
    if (TST(IGA, 5)) {
        /* the largest angle step between neighbouring segments */
        u8 mx = 0, d;
        unsigned r;

        for (r = 0; r < 4; r++) {
            if (r == seg_nr)
                continue;
            if (r != 0)
                d = (u8)subtract_r12_r13_negate_if_not_rets_r4(SNAP[r], SNAP[r - 1]);
            else
                d = (u8)subtract_r12_r13_negate_if_not_rets_r4(SNAP[0], SNAP[3]);
            if (mx < d)
                mx = d;
        }
        SNAP[seg_nr] = ((u8 *)0xF5A8U)[seg_nr];
        if (mx > c_iga_dif_max_er)
            ZS_U8(mis_iga_dif_ctr) = c_iga_dif_cycnr_er;
        if (ZS_U8(mis_iga_dif_ctr) != 0) {
            ZS_U8(mis_iga_dif_ctr)--;
            _putbit(1, IGA, 4);
        } else {
            _putbit(0, IGA, 4);
        }
    } else {
        unsigned r;

        for (r = 0; r < 4; r++)
            SNAP[r] = ((u8 *)0xF5A8U)[seg_nr];
        _putbit(1, IGA, 5);
    }
    _putbit(ZS_U16(mis_maf_dif_dly) != 0 || TST(lv_n_max_isa_err, 2) || TST(IGA, 4) ||
                (tco_st < c_tco_st_min_er && tco < c_tco_min_er) || t_ast < c_t_ast_dly_er,
            IGA, 2);
    if (ZS_U8(mis_er_cfg) & CYL) {
        u8 *c = (u8 *)0xC3BAU + seg_nr_er;

        if (*c != 0)
            (*c)--;
        else
            ZS_U8(iv_off_er) &= ~CYL;
    } else {
        ((u8 *)0xC3BAU)[seg_nr_er] = 2;
        ZS_U8(iv_off_er) |= CYL;
    }
    _putbit(1, ACT, 15);
    if (TST(IGA, 2) || ZS_U8(n_32_z_er) < c_n_min_er || n_32 > c_n_max_er || ZS_U8(mis_segt_inh) != 0 ||
        (ZS_U8(iv_off_er) & CYL) || TST(lv_cam_err, 5) || TST(lv_cam_err, 6) || TST(lv_cam_err, 2) ||
        TST(lv_cam_err, 3) || TST(lv_carb_err, 9) || !TST(can_fd58, 12) || TST(lv_diag_trip_avl_ivvt, 4) ||
        TST(lv_er_carb_b4, 8)) {
        ZS_U16(maf_min_er) = 0;
    } else {
        unsigned base, add;

        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__maf_min_er), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco__maf_min_er), tco);
        base = AT ? Get_IP_Word_3D_Table(CAL_AT(ip_maf_min_er_at)) : Get_IP_Word_3D_Table(CAL_AT(ip_maf_min_er_mt));
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__maf_min_er), n_32);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_amp__maf_min_er_add), amp);
        add = AT ? Get_IP_Word_3D_Table(CAL_AT(ip_maf_min_add_er_at))
                 : Get_IP_Word_3D_Table(CAL_AT(ip_maf_min_add_er_mt));
        ZS_U16(maf_min_er) = Sat_Sub_U16(base, ~add);
        if (maf_word >= ZS_U16(maf_min_er))
            _putbit(0, ACT, 15);
    }
    ZS_U8(n_32_z_er) = n_32;
}

/* the roughness of the segment and its threshold, the misfire counters */
void _near Calc_ER_Av_Seg(void)
{
    long x, s;
    unsigned r7, t;

    seg_t_cor = Sat_Add_S16_v2(seg_t_mes,
                               Mul_S16_Hi((int)(0U - ((unsigned *)0xF818U)[seg_nr_er]), seg_t_mes) >> 6);
    drv0_er = ((long)SEGT[4] - (long)SEGT[5]) * 4;
    drv1_er = (int)Sat_Sub_S16_v2(SEGT[2], SEGT[6]);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__drv2_er), n_32);
    x = (long)SEGT[0] - 2 * (long)SEGT[4] + (long)seg_t_cor;
    if (x > 0) {
        unsigned f = AT ? Get_IP_Byte_2D_Table(CAL_AT(ip_fac_drv2_er_at))
                        : Get_IP_Byte_2D_Table(CAL_AT(ip_fac_drv2_er_mt));

        r7 = Mul_Frac_U16_Sat((unsigned)x, f << 3) >> 1;
    } else {
        r7 = 0;
    }
    t = AT ? Get_IP_Byte_2D_Table(CAL_AT(ip_crlc_drv2_er_at)) : Get_IP_Byte_2D_Table(CAL_AT(ip_crlc_drv2_er_mt));
    drv2_mmv_er = (int)Interp_U16((unsigned)drv2_mmv_er, r7, t << 8);
    s = drv0_er - drv1_er + drv2_mmv_er;
    er_av = Sat_Sel_S16((unsigned)s, (unsigned)((unsigned long)s >> 16));
    Advance_Buffer_2(SEGT, 7, seg_t_cor);
    if (TST(ACT, 15)) {
        thd_er_av = (int)0x8000;
        mis_state_er &= ~CYL;
        return;
    }
    {
        int th;

        Get_IP_Word_Y_Axis(CAL_AT(ldpm_n__thd_er), ZS_U16(mis_crank_seg));
        Get_IP_Word_X_Axis(CAL_AT(ldpm_maf__thd_er), ZS_U16(mis_maf_in));
        th = (int)(AT ? Get_IP_Word_3D_Table(CAL_AT(ip_thd_er_at)) : Get_IP_Word_3D_Table(CAL_AT(ip_thd_er_mt)));
        th = Mul_S16_Q9_Sat(th, ZS_U8(g_c3b5));
        if (!TST(IGA, 0))
            th = Sat_Sub_S16_Min(th, (int)Mul_U16_Hi(seg_t_cor, fac_thd_ad_er));
        if (ZS_U8(mis_er_cfg) != 0x0F) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__mis_fac_thd_iv_er), ZS_U16(mis_crank_seg) >> 5);
            Get_IP_Word_X_Axis(CAL_AT(ldp_maf__mis_fac_thd_iv_er), ZS_U16(mis_maf_in));
            th = Read_MD_Signed(th, Get_IP_Byte_3D_Table(CAL_AT(ip_mis_fac_thd_iv_er)));
        }
        thd_er_av = th;
        mis_nr_tdc_er++;
        if (th > er_av) {
            unsigned *ctr;

            mis_state_er |= CYL;
            ((unsigned *)0xD088U)[seg_nr_er]++;
            ctr = (unsigned *)0xD096U + seg_nr_er;
            if (*ctr < 0xFFFF)
                (*ctr)++;
            if (ctr_mis_tot_dc < 0xFFFF)
                ctr_mis_tot_dc++;
            if (ctr_mis_tot_nvmy != 0xFFFFFFFFUL)
                ctr_mis_tot_nvmy++;
        } else {
            mis_state_er &= ~CYL;
        }
    }
}

/* the combustion diagnosis: the misfire's, the ignition duration's and
   the injection valve's share for the cylinder */
static u8 fac(unsigned off, unsigned pag)
{
    Get_Byte_Y_Axis(CAL_AT(ldpm_n_32__fac_er), ZS_U16(mis_crank_seg) >> 5);
    Get_Byte_X_Axis(CAL_AT(ldpm_maf_hb__fac_er), ZS_U8(diag_d049));
    return (u8)Read_Byte_Far_Scaled(off, pag);
}

void _near Diag_IV_Misfire(void)
{
    u8 cyl = CYL, sum = 0;

    if (mis_state_er & cyl)
        sum = fac(CAL_AT(id_fac_er));
    if ((igc_diag_mis & cyl) && igc_diag_mis != 0x0F)
        sum += fac(CAL_AT(id_fac_igc_dur));
    if (iv_diag_mis & cyl) {
        iv_diag_mis &= ~cyl;
        sum += 0x32;
    }
    er_igc_dur_iv_sum = sum;
}
