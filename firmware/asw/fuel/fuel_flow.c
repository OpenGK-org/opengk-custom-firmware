/*
 * The fast fuel cut-off's enable and the start torque, and the canister
 * purge's fuel flow.
 *
 * The fast fuel cut-off's enable (part load, warm, closed throttle, no
 * torque request, above a speed) and the start torque (from the start
 * speed difference and coolant temperature, rising at once, falling
 * through a filter).
 *
 * The fuel flow's additive adaptation (fuel_flow_add_ad_cp and its
 * delayed twin) by the purge state, and the injection time it adds
 * (ti_add_ad_cp_1); all zero while the purge is off (lv_cp_act bit 5).
 * The flow's rate limit: towards the target by at most the rising or
 * falling step for the air mass (near; its callers read R4).
 *
 * The assembly was tq_fcut.a66's dispatcher, jumping through the table at
 * 4692H (data_0xa0500.a66) into fuel_flow.a66's arms, which ended in the
 * shared tail L_B19C6 popping what the dispatcher pushed. Here the
 * dispatcher is a switch over near arms; the table still holds their
 * offsets (nothing jumps through it now), so they stay in this module's
 * segment. hi_iga.c reads nothing afterwards, nor do the other callers
 * (tools/callers.py). Replaces tq_fcut.a66 and fuel_flow.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/fuel/fuel.h"
#include "bits.h"

void _near Calc_FuelFlow_Add_CP_v2(void) __asm__("CALC_FUELFLOW_ADD_CP_V2");
void _near Calc_FuelFlow_Add_CP_3(void) __asm__("CALC_FUELFLOW_ADD_CP_3");
void _near Calc_Fuel_Flow_Add_Ad(void) __asm__("CALC_FUEL_FLOW_ADD_AD");
void _near Reset_fuel_flow_add_ad_cp_9be(void) __asm__("RESET_FUEL_FLOW_ADD_AD_CP_9BE");

void Calc_Fcut_Fast(void)
{
    if (!TST(lv_pl, 0) && !TST(lv_pl, 1))
        return;
    if (tco >= c_tco_min_fcut_fast && !TST(lv_maf_puls, 15) && !TST(lv_lam_fd2c, 4) && TST(lv_ch, 6) &&
        TST(lv_ct, 0) && tqi_req_tra == 0 && n_32 >= c_n_min_fcut_fast)
        _putbit(1, lv_fcut_fast, 0);
    else
        _putbit(0, lv_fcut_fast, 0);
    _putbit(0, lv_fcut_fast, 1);
}

void Calc_TQ_St(void)
{
    if (TST(lv_ast, 5))
        return;
    tq_st_1 = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x4686), n_dif_st + 0x8000U, tco) - 0x8000U;
    if (tq_st_1 >= tq_st)
        tq_st = tq_st_1;
    else
        tq_st = Interp_S16(tq_st, tq_st_1, (unsigned)c_tq_st_crlc << 8);
}

unsigned _near Calc_FuelFlow_Lgrd(unsigned tgt, unsigned cur)
{
    unsigned step;

    Get_IP_Word_Y_Axis(CAL_AT(ldpm_maf_cyl_ip_rel_flow_inc_cp), maf_cyl);
    step = Get_IP_Word_2D_Table(CAL_AT(ip_fuel_flow_lgrd_pos_cp__maf_cyl));
    if (Sat_Sub_U16(tgt, cur) > step)
        return Sat_Add_U16_FFFF(cur, step);
    step = Get_IP_Word_2D_Table(CAL_AT(ip_fuel_flow_lgrd_neg_cp__maf_cyl));
    if (Sat_Sub_U16(cur, tgt) > step)
        return Sat_Sub_U16(cur, step);
    return tgt;
}

/* the purge's fuel flow and its delayed value at the air mass's rate */
static unsigned ramp(unsigned *dly)
{
    unsigned f = Mul_U16_Hi(cl_mmv_old, rel_flow_cps_old_min);
    unsigned r = Mul_Shift_U16_Sat32(f, maf_cyl >> 1, 4);

    *dly = Mul_Shift_U16_Sat32(f, maf_dly_mmv >> 1, 4);
    return r;
}

void _near Calc_FuelFlow_Add_CP_v2(void)
{
    if (cp_tra_state == 3 || cp_tra_state == 4) {
        unsigned dly;

        fuel_flow_add_ad_cp = ramp(&dly);
        fuel_flow_add_ad_dly = dly;
    } else if (cp_tra_state >= 5 && cp_tra_state <= 8) {
        fuel_flow_add_ad_cp = Mul_Shift_U16_Sat32(maf_cps_dly, cl_mmv_di, 13);
    } else {
        fuel_flow_add_ad_cp = 0;
        fuel_flow_add_ad_dly = 0;
    }
}

void _near Calc_FuelFlow_Add_CP_3(void)
{
    unsigned dly;
    unsigned f = ramp(&dly);

    if (lv_fcut_fast & (1U << 6)) {
        fuel_flow_add_ad_cp = f;
        fuel_flow_add_ad_dly = dly;
    } else {
        fuel_flow_add_ad_cp = Calc_FuelFlow_Lgrd(f, fuel_flow_add_ad_cp);
        fuel_flow_add_ad_dly = Calc_FuelFlow_Lgrd(dly, fuel_flow_add_ad_dly);
    }
}

void _near Calc_Fuel_Flow_Add_Ad(void)
{
    fuel_flow_add_ad_cp = Calc_FuelFlow_Lgrd(Mul_Shift_U16_Sat32(cl_mmv, maf_cps_dly, 13), fuel_flow_add_ad_cp);
    fuel_flow_add_ad_dly =
        Calc_FuelFlow_Lgrd(Mul_Shift_U16_Sat32(cl_mmv, maf_cps_dly_2_mmv, 13), fuel_flow_add_ad_dly);
}

void _near Reset_fuel_flow_add_ad_cp_9be(void)
{
    fuel_flow_add_ad_cp = 0;
    fuel_flow_add_ad_dly = 0;
}

void Calc_FuelFlow_Add_CP(void)
{
    if (!(lv_cp_act & (1U << 5))) {
        fuel_flow_add_ad_cp = 0;
        fuel_flow_add_ad_dly = 0;
        ti_add_ad_cp_1 = 0;
        return;
    }
    switch (cp_state) {
    case 1:
    case 2: Calc_FuelFlow_Add_CP_v2(); break;
    case 3: Calc_FuelFlow_Add_CP_3(); break;
    case 4:
    case 5: Calc_Fuel_Flow_Add_Ad(); break;
    case 6: Reset_fuel_flow_add_ad_cp_9be(); break;
    }
    ti_add_ad_cp_1 = multipied_r12_r13_UGT_r14_rets_r4(fuel_flow_add_ad_cp >> 4, c_iv_cp >> 5, n_C93C);
}
