/*
 * Canister purge: the relative purge flow by cp_state (1 closing, 2 to its
 * minimum or the requested value, 3 integrating while the lambda
 * disturbance allows, 4 from the vapour concentration, 5 closing at the
 * air mass's rate, 6 the ramp's wait), the lambda disturbance it causes
 * (lam_dif_cp beyond the correction band, ti_lam_cp_1) and, out of range,
 * back to state 1.
 *
 * The assembly was di.a66's dispatcher, jumping through the table at
 * 46B4H (data_0xa0500.a66) into arms in rel.a66 and cp_purge_2.a66 that
 * ended in cp_purge_2.a66's tail L_B2692 popping the R8/R9 it pushed;
 * that kept the three in assembly. Here the dispatcher is a switch over
 * near arms; the table still holds their offsets (nothing jumps through
 * it now), so they stay at di.a66's place in the layout, in the segment
 * of cp_flow.c (the air mass delay and fuel flow, called near). Near:
 * cp_entry.c calls it. Callers read nothing afterwards (tools/callers.py).
 * Replaces di.a66, rel.a66 and cp_purge_2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void _near CanPurge_Calc_RelFlow(void) __asm__("CANPURGE_CALC_RELFLOW");
void _near CanPurge_Calc_Flow_4(void) __asm__("CANPURGE_CALC_FLOW_4");
void _near CanPurge_Calc_Flow_3(void) __asm__("CANPURGE_CALC_FLOW_3");
void _near CanPurge_Calc_Flow(void) __asm__("CANPURGE_CALC_FLOW");
void _near CanPurge_Calc_LamDif(void) __asm__("CANPURGE_CALC_LAMDIF");
void _near CanPurge_Calc_LamDif_2(void) __asm__("CANPURGE_CALC_LAMDIF_2");
void _near CanPurge_Ramp_Open(void) __asm__("CANPURGE_RAMP_OPEN");
void _near Set_cp_state_68c(void) __asm__("SET_CP_STATE_68C");
void _near Calc_MAF_Cyl_Delay(void) __asm__("CALC_MAF_CYL_DELAY");
void _near CanPurge_Calc_FuelFlow(void) __asm__("CANPURGE_CALC_FUELFLOW");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define fast lv_fcut_fast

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
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(lv_iga_cc2b));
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
    if (!TST(fast, 12) && rel_flow_cps <= ZS_U16(cp_flow_lim) && fuel_flow_cp <= ZS_S16(lv_cp_cf10)) {
        unsigned fac;

        Get_IP_Word_Y_Axis(CAL_AT(ldp_cl_mmv_ip_rel_flow_fac_cp), cl_mmv);
        fac = Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_fac_cp__cl_mmv));
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
        rel_flow_cps =
            Sat_Add_U16_FFFF(rel_flow_cps, Mul_Q15_Sat(Get_IP_Word_2D_Table(CAL_AT(ip_rel_flow_inc_cp__maf_cyl)), fac));
    } else {
        _putbit(1, fast, 12);
        if (lam_p_sum_cp == 0)
            lam_p_sum_cp = ZS_U8(lv_cp_cf92);
        old_min();
    }
    lam_dif(Sat_Sub_S16(ZS_S16(cp_flow), lam_bank_1_lam_up_ti_lam));
    if (TST(fast, 12) && (unsigned char)(ZS_U8(lv_cp_cf92) - lam_p_sum_cp) >= c_lam_p_ctr_max_cp) {
        /* the disturbance's count is up: its injection time if rich */
        if (lam_dif_cp > 0) {
            _putbit(1, fast, 6);
            ti_lam_cp_1 = lam_dif_cp;
        }
        lam_dif_cp = 0;
        lam_p_sum_cp = 0;
        _putbit(0, fast, 12);
        _putbit(1, fast, 7);
        return;
    }
    if (lam_dif_cp > c_lam_dif_max_cp) {
        cl_mmv_old = cl_mmv;
        rel_flow_cps_old = rel_flow_cps_dly_mmv;
        rel_flow_cps_old_min = rel_flow_cps_dly_mmv;
        _putbit(1, fast, 6);
        ti_lam_cp_1 = c_lam_dif_max_cp;
    } else if (fuel_flow_add_ad_cp != 0 && lam_dif_cp < (int)(0U - (unsigned)c_lam_dif_max_cp) &&
               cl_mmv < cl_mmv_old) {
        cl_mmv_old = cl_mmv;
    } else {
        ti_lam_cp_1 = 0;
        _putbit(0, fast, 6);
    }
    Calc_MAF_Cyl_Delay();
    CanPurge_Calc_FuelFlow();
}

void _near CanPurge_Calc_LamDif(void)
{
    if (ZS_S16(lv_cp_cf10) > 0)
        rel_flow_cps = multipied_r12_r13_UGT_r14_rets_r4(ZS_U16(lv_cp_cf10), 0x40, Mul_U16_Hi(maf_cyl, cl_mmv));
    else
        rel_flow_cps = 0;
    Calc_MAF_Cyl_Delay();
    lam_ti();
}

void _near CanPurge_Calc_LamDif_2(void)
{
    if (rel_flow_cps == 0) {
        _putbit(1, fast, 8);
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
        _putbit(1, fast, 11);
        if (rel_flow_cps != 0)
            rel_flow_cps = Sat_Sub_U16(rel_flow_cps, dec_step());
    } else {
        _putbit(0, fast, 11);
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
