/*
 * Canister purge: the relative purge flow, its interruption, and the air
 * mass delay and fuel vapour flow it works with.
 *
 * CanPurge_Calc_RelFlow: the relative purge flow by cp_state (1 closing, 2
 * to its minimum or the requested value, 3 integrating while the lambda
 * disturbance allows, 4 from the vapour concentration, 5 closing at the
 * air mass's rate, 6 the ramp's wait), the lambda disturbance it causes
 * (lam_dif_cp beyond the correction band, ti_lam_cp_1) and, out of range,
 * back to state 1.
 *
 * The interruption state machine: cp_norm_deac_state 1 or 2 holds the
 * purge and saves its lambda and flow values, counting the time; back at 0
 * it restores them and resumes at state 3 or 4 if the interruption was
 * short enough, else ramps open again.
 *
 * The cylinder air mass's transport delay (a second-order delay with the
 * air mass's time constant, filtered once more) and the fuel vapour flow
 * from the purge with the lambda deviation and the purge's lambda share
 * cl (filtered by speed and air mass when the pressure allows).
 *
 * The assembly was di.a66's dispatcher, jumping through the table at
 * 46B4H (data_0xa0500.a66) into arms in rel.a66 and cp_purge_2.a66 that
 * ended in cp_purge_2.a66's tail L_B2692 popping the R8/R9 it pushed.
 * Here the dispatcher is a switch over near arms; the table still holds
 * their offsets (nothing jumps through it now), so they stay at di.a66's
 * place in the layout. Near: cp_deac.c calls these with CALLA. Callers
 * read nothing afterwards (tools/callers.py). Replaces di.a66, rel.a66
 * and cp_purge_2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

void _near CanPurge_Calc_Flow_4(void) __asm__("CANPURGE_CALC_FLOW_4");
void _near CanPurge_Calc_Flow_3(void) __asm__("CANPURGE_CALC_FLOW_3");
void _near CanPurge_Calc_Flow(void) __asm__("CANPURGE_CALC_FLOW");
void _near CanPurge_Calc_LamDif(void) __asm__("CANPURGE_CALC_LAMDIF");
void _near CanPurge_Calc_LamDif_2(void) __asm__("CANPURGE_CALC_LAMDIF_2");
void _near CanPurge_Ramp_Open(void) __asm__("CANPURGE_RAMP_OPEN");
void _near Set_cp_state_68c(void) __asm__("SET_CP_STATE_68C");

#define fast flags_fd10
#define U16(n) ZS_U16(n)
#define MULT(a, b, c) MulDiv_U16_Round_Sat(a, b, c)

/* the delay of the purge's lambda effect: the air mass's time constant
   / 400h plus c_t_dly_cp_cl */
static void resume(void)
{
    cp_tra_state = 0;
    maf_cyl_dly_old = maf_cyl;
    maf_cyl_old2 = maf_cyl;
    maf_cyl_old = maf_cyl;
    maf_dly_mmv = 0;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    ZS_U8(lam_sum_cp) = (unsigned char)(Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cp__maf_cyl)) >> 10) + c_t_dly_cp_cl;
}

void _near CanPurge_Control_SM(void)
{
    switch (cp_norm_deac_state) {
    case 0:
        if (U16(state_cp_ctl) == 2) {
            /* after a deactivation */
            if (t_di_max_cp < c_t_di_max_cp) {
                cl_mmv = cl_mmv_di;
                rel_flow_cps = rel_flow_cps_di;
                U16(cp_flow) = lam_0_cp_di;
                cp_state = 4;
                resume();
            } else {
                PUTFLAG(0, lv_ramp_open_end);
                PUTFLAG(0, cp_intr);
                if (cp_state == 1) {
                    cp_tra_state = 0;
                } else {
                    cp_tra_state = 11;
                    cp_state = 6;
                }
            }
            U16(state_cp_ctl) = 0;
            t_di_max_cp = 0;
        } else if (U16(state_cp_ctl) == 1) {
            /* after an interruption of the ramp */
            if (t_di_ramp_open_cp < c_t_di_ramp_open_cp) {
                cl = cl_di;
                cl_mmv = cl_mmv_di;
                cl_mmv_old = cl_mmv_old_di;
                rel_flow_cps = rel_flow_cps_di;
                rel_flow_cps_old = rel_flow_cps_old_di;
                rel_flow_cps_old_min = rel_flow_cps_old_di;
                U16(cp_flow) = lam_0_cp_di;
                cp_state = 3;
                resume();
            } else if (cp_state == 1) {
                cp_tra_state = 0;
            } else if (c_t_wait_ramp_open == 0) {
                cp_state = 3;
                cp_tra_state = 0;
            } else {
                cp_state = 6;
                cp_tra_state = 11;
            }
            U16(state_cp_ctl) = 0;
            t_di_ramp_open_cp = 0;
        }
        break;
    case 1:
        if (cp_norm_deac_state == (int)U16(state_cp_ctl)) {
            t_di_ramp_open_cp++;
        } else {
            cl_di = cl;
            cl_mmv_di = cl_mmv;
            cl_mmv_old_di = cl_mmv_old;
            rel_flow_cps_di = rel_flow_cps;
            rel_flow_cps_old_di = rel_flow_cps_old;
            lam_0_cp_di = U16(cp_flow);
            U16(state_cp_ctl) = cp_norm_deac_state;
        }
        break;
    case 2:
        if (cp_norm_deac_state == (int)U16(state_cp_ctl)) {
            t_di_max_cp++;
        } else {
            cl_mmv_di = cl_mmv;
            rel_flow_cps_di = rel_flow_cps;
            lam_0_cp_di = U16(cp_flow);
            U16(state_cp_ctl) = cp_norm_deac_state;
        }
        break;
    }
}

/* the flow's steps for the air mass: closing, opening */
static unsigned dec_step(void)
{
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    return Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_dec_cp__maf_cyl));
}

static void old_min(void)
{
    rel_flow_cps_old_min = rel_flow_cps_old < rel_flow_cps_dly_mmv ? rel_flow_cps_old : rel_flow_cps_dly_mmv;
}

/* towards tgt from below by at most the opening step (the axis set) */
static void up(unsigned tgt)
{
    unsigned step = Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_inc_cp__maf_cyl));

    if (Sat_Sub_U16(tgt, rel_flow_cps) > step)
        rel_flow_cps = Sat_Add_U16_FFFF(rel_flow_cps, step);
    else
        rel_flow_cps = tgt;
}

/* the lambda disturbance: beyond the correction band, else 0 */
static void lam_dif(int d)
{
    if (d <= c_lam_cor_min_cp)
        lam_dif_cp = Sat_Sub_S16(d, c_lam_cor_min_cp);
    else if (d > c_lam_cor_max_cp)
        lam_dif_cp = Sat_Sub_S16(d, c_lam_cor_max_cp);
    else
        lam_dif_cp = 0;
}

/* the filtered lambda injection time against the purge's, then the fuel */
static void lam_ti(void)
{
    unsigned k;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_dly_mmv_ti_lam_cp_crlc), maf_dly_mmv);
    k = Get_IP_Word_2D_Table(CAL_AT(ip_ti_lam_cp_crlc__maf_dly_mmv));
    ti_lam_cp_mmv = Interp_S16(ti_lam_cp_mmv, lam_bank_1_lam_up_ti_lam, k);
    lam_dif(Sat_Sub_S16(ZS_S16(cp_flow), ti_lam_cp_mmv));
    CanPurge_Calc_FuelFlow();
}

void _near CanPurge_Calc_Flow_4(void)
{
    unsigned step;

    if (cp_tra_state == 0) {
        rel_flow_cps = 0;
        return;
    }
    step = dec_step();
    if (step < rel_flow_cps) {
        rel_flow_cps = Sat_Sub_U16(rel_flow_cps, step);
        if (cp_tra_state == 3)
            old_min();
    } else {
        cp_tra_state = 0;
        rel_flow_cps = 0;
    }
}

void _near CanPurge_Calc_Flow_3(void)
{
    unsigned tgt, step;

    if (ZS_U16(cp_vsmdl_7) == 0) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_rel_flow_min_cps), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(maf_word_byte_1_));
        tgt = Get_IP_Word_3D_Table(CAL_AT(ip_rel_flow_min_cps__n_32__maf));
    } else {
        tgt = ZS_U16(cp_vsmdl_8);
    }
    if (tgt == rel_flow_cps) {
        cp_tra_state = 0;
        return;
    }
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    if (cp_tra_state == 1 || cp_tra_state == 12 || cp_tra_state == 0) {
        up(tgt);
        return;
    }
    step = Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_dec_cp__maf_cyl));
    if (Sat_Sub_U16(rel_flow_cps, tgt) > step)
        rel_flow_cps = Sat_Sub_U16(rel_flow_cps, step);
    else
        up(tgt);
    if (cp_tra_state == 4)
        old_min();
}

void _near CanPurge_Calc_Flow(void)
{
    if (!TST(fast, 12) && rel_flow_cps <= ZS_U16(cp_flow_lim) && fuel_flow_cp <= ZS_S16(cp_fuel_lim)) {
        unsigned fac;

        Get_IP_Word_Y_Axis(CAL_AT(ldp_cl_mmv_ip_rel_flow_fac_cp), cl_mmv);
        fac = Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_fac_cp__cl_mmv));
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
        rel_flow_cps =
            Sat_Add_U16_FFFF(rel_flow_cps, Mul_Q15_Sat(Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_inc_cp__maf_cyl)), fac));
    } else {
        _putbit(1, fast, 12);
        if (lam_p_sum_cp == 0)
            lam_p_sum_cp = ZS_U8(lam_p_ctr_save);
        old_min();
    }
    lam_dif(Sat_Sub_S16(ZS_S16(cp_flow), lam_bank_1_lam_up_ti_lam));
    if (TST(fast, 12) && (unsigned char)(ZS_U8(lam_p_ctr_save) - lam_p_sum_cp) >= c_lam_p_ctr_max_cp) {
        /* the disturbance's count is up: its injection time if rich */
        if (lam_dif_cp > 0) {
            PUTFLAG(1, lv_ti_lam_cor_cp);
            ti_lam_cp_1 = lam_dif_cp;
        }
        lam_dif_cp = 0;
        lam_p_sum_cp = 0;
        _putbit(0, fast, 12);
        PUTFLAG(1, lv_ramp_open_end);
        return;
    }
    if (lam_dif_cp > c_lam_dif_max_cp) {
        cl_mmv_old = cl_mmv;
        rel_flow_cps_old = rel_flow_cps_dly_mmv;
        rel_flow_cps_old_min = rel_flow_cps_dly_mmv;
        PUTFLAG(1, lv_ti_lam_cor_cp);
        ti_lam_cp_1 = c_lam_dif_max_cp;
    } else if (fuel_flow_add_ad_cp != 0 && lam_dif_cp < (int)(0U - (unsigned)c_lam_dif_max_cp) &&
               cl_mmv < cl_mmv_old) {
        cl_mmv_old = cl_mmv;
    } else {
        ti_lam_cp_1 = 0;
        PUTFLAG(0, lv_ti_lam_cor_cp);
    }
    Calc_MAF_Cyl_Delay();
    CanPurge_Calc_FuelFlow();
}

void _near CanPurge_Calc_LamDif(void)
{
    if (ZS_S16(cp_fuel_lim) > 0)
        rel_flow_cps = MulDiv_U16_Round_Sat(ZS_U16(cp_fuel_lim), 0x40, Mul_U16_Hi(maf_cyl, cl_mmv));
    else
        rel_flow_cps = 0;
    Calc_MAF_Cyl_Delay();
    lam_ti();
}

void _near CanPurge_Calc_LamDif_2(void)
{
    if (rel_flow_cps == 0) {
        PUTFLAG(1, lv_ramp_close_end);
        return;
    }
    rel_flow_cps = Sat_Sub_U16(rel_flow_cps, dec_step());
    Calc_MAF_Cyl_Delay();
    lam_ti();
}

void _near CanPurge_Ramp_Open(void)
{
    t_wait_ramp_open++;
    if (t_wait_ramp_open < c_t_wait_ramp_open) {
        PUTFLAG(1, lv_wait_ramp_open_cp);
        if (rel_flow_cps != 0)
            rel_flow_cps = Sat_Sub_U16(rel_flow_cps, dec_step());
    } else {
        PUTFLAG(0, lv_wait_ramp_open_cp);
        t_wait_ramp_open = 0;
    }
}

void _near Set_cp_state_68c(void)
{
    cp_state = 1;
}

void _near CanPurge_Calc_RelFlow(void)
{
    switch ((unsigned)cp_state) {
    case 1: CanPurge_Calc_Flow_4(); break;
    case 2: CanPurge_Calc_Flow_3(); break;
    case 3: CanPurge_Calc_Flow(); break;
    case 4: CanPurge_Calc_LamDif(); break;
    case 5: CanPurge_Calc_LamDif_2(); break;
    case 6: CanPurge_Ramp_Open(); break;
    default: Set_cp_state_68c(); break;
    }
}

void _near Calc_MAF_Cyl_Delay(void)
{
    unsigned t, k1, k2, a, b;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    t = Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_cp__maf_cyl));
    U16(t_dly_maf_cyl) = t;
    U16(t_dly_maf_cyl_sq) = MULT(t >> 1, t >> 1, 0xC000);
    U16(t_dly_maf_cyl_den) = Sat_Add_U16_FFFF((U16(t_dly_maf_cyl) >> 6) + 0x10, U16(t_dly_maf_cyl_sq));
    k1 = Div_Frac_U16_Q16(Sat_Add_S16_v2(U16(t_dly_maf_cyl_sq), Sat_Sub_S16_v2(0x10, U16(t_dly_maf_cyl) >> 6)),
                          U16(t_dly_maf_cyl_den));
    a = Mul_S16_Hi(Sat_Sub_S16_v2(maf_cyl, maf_cyl_dly_old), k1);
    k2 = Div_Q16_Round(Sat_Sub_S16_v2(0x10, U16(t_dly_maf_cyl_sq)), U16(t_dly_maf_cyl_den) << 1);
    b = Mul_Q14_Sat_S16(Sat_Sub_S16_v2(maf_cyl_old, maf_cyl_dly), k2);
    maf_cyl_dly_old = maf_cyl_dly;
    maf_cyl_dly = Sat_Add_S16_v2(maf_cyl_old2, Sat_Add_S16(a, b));
    maf_cyl_old2 = maf_cyl_old;
    maf_cyl_old = maf_cyl;
    maf_dly_mmv = Interp_U16(maf_dly_mmv, maf_cyl_dly, c_maf_cyl_dly_crlc);
}

void _near CanPurge_Calc_FuelFlow(void)
{
    unsigned x;

    x = Div_Q16_Round(Mul_S16_Hi(lam_dif_cp, maf_dly_mmv), c_fuel_fac_cp);
    fuel_flow_cp = Sat_Add_U16(fuel_flow_add_ad_dly >> 1, (unsigned)((int)x >> 1));
    if (ZS_U8(lam_sum_cp) != 0) {
        ZS_U8(lam_sum_cp)--;
        return;
    }
    if (fuel_flow_cp < 0 || maf_cps_dly_2_mmv == 0) {
        cl = 0;
    } else {
        x = Div_Frac_U16_Q16(fuel_flow_cp >> 2, maf_cps_dly_2_mmv);
        cl = x < c_cl_max_cp ? x : c_cl_max_cp;
    }
    if (FLAG(lv_n_maf_dyw) && prs_cps > c_prs_max_3_cps && (int)U16(cp_fuel_lim) > 0) {
        unsigned crlc;

        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_rel_flow_min_cps), n_32);
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(maf_word_byte_1_));
        if (cp_state == 3)
            crlc = Get_IP_Word_3D_Table(CAL_AT(ip_cl_crlc_ramp_open__n_32__maf));
        else
            crlc = Get_IP_Word_3D_Table(CAL_AT(ip_cl_crlc__n_32__maf));
        cl_mmv = Interp_U16(cl_mmv, cl, crlc);
    }
}
