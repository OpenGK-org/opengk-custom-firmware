/*
 * Canister purge solenoid: the reset, the flow set point and PWM duty
 * (every other call: lv_fcut_fast bit 14 toggles), the flow's dynamics (a
 * second-order delay of the relative flow and of the purge air mass, each
 * with its time constant from a map) and the solenoid's adaptation of the
 * duty offset.
 *
 * CanPurgeSol_Adapt is a scheduler task (0A2284H). With the adaptation
 * neither stepping nor replaying its memory, it stores R9 as it found it
 * (the caller's), so the C takes R9 as a parameter (c166_regparam; still
 * restored). CanPurge_Reset, CanPurge_Calc_PWM and CPS_CPPWM_Control are
 * near. Replaces cps.a66. Callers read nothing afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

void CanPurge_Calc_PWM_Prs(void) __asm__("CANPURGE_CALC_PWM_PRS");
void Init_CPS_CPPWM(void) __asm__("INIT_CPS_CPPWM");
void _near CanPurge_Calc_PWM(void) __asm__("CANPURGE_CALC_PWM");
void _near CPS_CPPWM_Control(void) __asm__("CPS_CPPWM_CONTROL");
void CanPurgeSol_Adapt(unsigned r9 __attribute__((c166_regparam("R9")))) __asm__("CANPURGESOL_ADAPT");

#define U16(n) ZS_U16(n)
#define MULT(a, b, c) MulDiv_U16_Round_Sat(a, b, c)

void _near CanPurge_Reset(void)
{
    Init_CPS_CPPWM();
    fuel_flow_cp = 0;
    rel_flow_cps = 0;
    rel_flow_cps_old = 0;
    rel_flow_cps_old_min = 0;
    maf_cyl_dly = 0;
    maf_dly_mmv = 0;
    cl = c_cl_st_cp;
    cl_mmv = c_cl_st_cp;
    cl_mmv_old = 0;
    cl_mmv_di = 0;
    _putbit(0, lv_fcut_fast, 7);
    _putbit(0, lv_fcut_fast, 9);
    _putbit(0, lv_fcut_fast, 8);
    _putbit(0, lv_fcut_fast, 11);
    _putbit(0, lv_fcut_fast, 10);
    maf_cyl_old = maf_cyl;
    maf_cyl_old2 = maf_cyl;
    maf_cyl_dly_old = maf_cyl;
    ti_lam_cp_1 = 0;
    _putbit(0, lv_fcut_fast, 6);
    _putbit(0, lv_fcut_fast, 12);
    lam_p_sum_cp = 0;
    t_di_max_cp = 0;
    t_di_ramp_open_cp = 0;
    t_wait_ramp_open = 0;
    cp_norm_deac_state = 0;
    U16(state_cp_ctl) = 0;
}

void CanPurge_Calc_PWM_Prs(void)
{
    unsigned d;
    _Bool odd;

    if (conf_cp == 0)
        return;
    odd = TST(lv_fcut_fast, 14);
    _putbit(!odd, lv_fcut_fast, 14);
    if (odd)
        return;
    prs_cps = Sat_Sub_S16_v2(amp, map);
    if (TST(lv_cp_act, 5)) {
        if (TST(lv_act_diagcps, 3) || rel_flow_cps > 0) {
            CanPurge_Calc_PWM();
            CPS_CPPWM_Control();
        } else {
            Init_CPS_CPPWM();
        }
        d = Sat_Add_S16_v2(cppwm, c_cppwm_as >> 1);
    } else {
        Init_CPS_CPPWM();
        d = 0x24D;
    }
    if (TST(state_out_act, 11))
        d = (unsigned)ZS_U8(cppwm_cps_test) << 7;
    if (d > 0x7DB2)
        cppwm_cps = 0x7DB2;
    else if (d < 0x24D)
        cppwm_cps = 0x24D;
    else
        cppwm_cps = d;
    if (!TST(state_out_req, 8))
        U16(cps_pwm_cmp) = (unsigned)(((unsigned long)U16(cps_pwm_base) * (unsigned)(cppwm_cps << 1)) >> 16);
    _putbit(cppwm != 0, lv_fcut_fast, 13);
}

void Call_CanPurge_Calc_PWM_Prs(void)
{
    CanPurge_Calc_PWM_Prs();
}

void Init_CPS_CPPWM(void)
{
    cppwm = 0;
    flow_sp_cps = 0;
    flow_cor_cps = 0;
    maf_cps = 0;
    maf_cps_dly = 0;
    U16(maf_cps_dly_z1) = 0;
    maf_cps_dly_2 = 0;
    U16(maf_cps_dly_2_z1) = 0;
    maf_cps_dly_2_mmv = 0;
    rel_flow_cps_av = 0;
    U16(rel_flow_cps_av_z1) = 0;
    U16(rel_flow_cps_av_z2) = 0;
    rel_flow_cps_dly = 0;
    U16(rel_flow_cps_dly_z1) = 0;
    rel_flow_cps_dly_mmv = 0;
}

void _near CanPurge_Calc_PWM(void)
{
    unsigned char f;
    unsigned x;

    if (TST(lv_act_diagcps, 3)) {
        flow_sp_cps = flow_sp_cps_ext;
    } else {
        x = U16(cp_flow_lim) < rel_flow_cps ? U16(cp_flow_lim) : rel_flow_cps;
        flow_sp_cps = Mul_Shift_U16_Sat32(x, maf_cyl, 8);
    }
    /* the ambient pressure and air temperature factors */
    Get_IP_Word_Y_Axis(CAL_AT(ldp_amp_ip_fac_amp_cp), amp);
    f = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_amp_cp__amp));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tia_ip_fac_tia_cp), tia);
    f = Mul_S16_Q7_Sat(f, Get_IP_Byte_2D_Table(CAL_AT(ip_fac_tia_cp__tia)));
    flow_cor_cps = Mul_Frac_Sat_x2(flow_sp_cps, f);
    Get_IP_Word_Y_Axis(CAL_AT(ldp_flow_cor_cps_ip_cppwm), flow_cor_cps);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_prs_cps_ip_cppwm), prs_cps + 0x8000U);
    x = Get_IP_Word_3D_Table(CAL_AT(ip_cppwm__flow_cor_cps__prs_cps));
    if (x > 0x7FFF)
        x = 0x7FFF;
    cppwm_sp = Sat_Sub_U16(x, cppwm_add_ad);
    /* the purge air mass the valve passes at this pressure */
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_prs_cps_ip_cppwm), prs_cps + 0x8000U);
    x = Div_Frac_U16_Q16(Get_IP_Word_2D_Table(CAL_AT(ip_maf_cps__prs_cps)) >> 1, (unsigned)f << 8);
    maf_cps = x < flow_sp_cps ? x : flow_sp_cps;
    U16(rel_flow_cps_av_z2) = U16(rel_flow_cps_av_z1);
    U16(rel_flow_cps_av_z1) = rel_flow_cps_av;
    rel_flow_cps_av = MULT(maf_cps, 0x100, maf_cyl);
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_vb_ip_cppwm_vb_add), vb);
    cppwm = Sat_Add_S16_v2(cppwm_sp, Get_IP_Word_2D_Table(CAL_AT(ip_cppwm_vb_add__vb)) - 0x4000);
}

/* the delay's coefficients from its time constant t: t^2/2^2 * 4CCCh,
   the two gains (t_dly_cps, t_dly_cps_sq, t_dly_cps_den kept) */
static void coeffs(unsigned t, unsigned *k1, unsigned *k2)
{
    U16(t_dly_cps) = t;
    U16(t_dly_cps_sq) = MULT(t >> 1, t >> 1, 0x4CCC);
    U16(t_dly_cps_den) = Sat_Add_U16_FFFF((U16(t_dly_cps) >> 7) + 1, U16(t_dly_cps_sq));
    *k1 = Div_Frac_U16_Q16(Sat_Add_S16_v2(U16(t_dly_cps_sq), Sat_Sub_S16_v2(1, U16(t_dly_cps) >> 7)),
                           U16(t_dly_cps_den));
    *k2 = Div_Q16_Round(Sat_Sub_S16_v2(1, U16(t_dly_cps_sq)), U16(t_dly_cps_den) << 1);
}

void _near CPS_CPPWM_Control(void)
{
    unsigned k1, k2, a, b, y;

    /* the relative flow, delayed by the engine speed's time constant */
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_ip_t_dly_cppwm), n_32);
    coeffs(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cppwm__n_32)), &k1, &k2);
    a = Mul_S16_Hi(Sat_Sub_S16_v2(rel_flow_cps_av, U16(rel_flow_cps_dly_z1)), k1);
    b = Mul_Q14_Sat_S16(Sat_Sub_S16_v2(U16(rel_flow_cps_av_z1), rel_flow_cps_dly), k2);
    U16(rel_flow_cps_dly_z1) = rel_flow_cps_dly;
    rel_flow_cps_dly = Sat_Add_S16_v2(U16(rel_flow_cps_av_z2), Sat_Add_S16(a, b));
    rel_flow_cps_dly_mmv = Interp_U16(rel_flow_cps_dly_mmv, rel_flow_cps_dly,
                                      Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_cps_dly_crlc__n_32)));
    U16(maf_cps_dly_z2) = U16(maf_cps_dly_z1);
    U16(maf_cps_dly_z1) = maf_cps_dly;
    y = Mul_Shift_U16_Sat32(rel_flow_cps_dly_mmv, maf_cyl, 8);
    maf_cps_dly = y < maf_cps ? y : maf_cps;

    /* the purge air mass, delayed by the air mass's time constant */
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    coeffs(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cp__maf_cyl)), &k1, &k2);
    a = Mul_S16_Hi(Sat_Sub_S16_v2(maf_cps_dly, U16(maf_cps_dly_2_z1)), k1);
    b = Mul_Q14_Sat_S16(Sat_Sub_S16_v2(U16(maf_cps_dly_z1), maf_cps_dly_2), k2);
    U16(maf_cps_dly_2_z1) = maf_cps_dly_2;
    maf_cps_dly_2 = Sat_Add_S16_v2(U16(maf_cps_dly_z2), Sat_Add_S16(a, b));
    maf_cps_dly_2_mmv = Interp_U16(maf_cps_dly_2_mmv, maf_cps_dly_2, c_maf_cps_dly_crlc);
}

void CanPurgeSol_Adapt(unsigned r9 __attribute__((c166_regparam("R9"))))
{
    if (conf_cp == 0 || lc_cps_ad_ena == 0)
        return;
    if (TST(lv_cdn_diag_maf_dif_ch_int, 14) && cp_state == 4 && prs_cps > c_prs_ad_max_cps &&
        flow_cor_cps < c_flow_ad_max_cps) {
        switch (cps_ad_step_ctr) {
        case 0:
            /* lean enough: start stepping the offset */
            if (cl_mmv >= c_cl_ad_max_cps) {
                flow_cor_cps_old = flow_cor_cps;
                r9 = cppwm_add_ad;
                cps_ad_step_ctr = 1;
            }
            break;
        case 1:
            if (cl_mmv < c_cl_ad_max_hys_cps) {
                r9 = cppwm_add_ad;
                cps_ad_step_ctr = 2;
            } else if (cppwm_add_ad < c_cppwm_ad_max) {
                r9 = cppwm_add_ad + c_cppwm_ad;
            } else {
                r9 = c_cppwm_ad_max;
            }
            break;
        case 2:
            if (t_cps_ad < c_t_ad_max_cps && cl_mmv >= c_cl_ad_min_cps) {
                t_cps_ad++;
                r9 = cppwm_add_ad;
            } else {
                t_cps_ad = 0;
                cps_ad_step_ctr = 0;
                if (cl_mmv >= c_cl_ad_min_cps)
                    cppwm_ad_mem = cppwm_add_ad;
            }
            break;
        }
    } else {
        t_cps_ad = 0;
        cps_ad_step_ctr = 0;
    }
    /* idle: the learnt offset, scaled down as the flow nears its maximum */
    if (cps_ad_step_ctr == 0 && cppwm_ad_mem != 0) {
        if (flow_cor_cps <= flow_cor_cps_old)
            r9 = cppwm_ad_mem;
        else if (flow_cor_cps < c_flow_ad_max_cps)
            r9 = Mul_U16_Hi(cppwm_ad_mem, Div_Frac_U16_Q16(c_flow_ad_max_cps - flow_cor_cps,
                                                           c_flow_ad_max_cps - flow_cor_cps_old));
        else
            r9 = 0;
    }
    cppwm_add_ad = r9;
}
