/*
 * Canister purge: the fuel flow's additive adaptation (fuel_flow_add_ad_cp
 * and its delayed twin) by the purge state, and the injection time it
 * adds (ti_add_ad_cp_1); all zero while the purge is off (lv_cp_act bit 5).
 *
 * The assembly was tq_fcut.a66's dispatcher, jumping through the table at
 * 4692H (data_0xa0500.a66) into this module's arms, which ended in the
 * shared tail L_B19C6 popping what the dispatcher pushed; that kept both
 * in assembly. Here the dispatcher is a switch over near arms; the table
 * still holds their offsets (nothing jumps through it now), so they stay
 * in this module's segment, at fuel_flow.a66's place in the layout, next
 * to fuel_lgrd.c (its rate limit, called near). hi_iga.c reads nothing
 * afterwards. Replaces tq_fcut.a66 and fuel_flow.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_FuelFlow_Add_CP(void) __asm__("CALC_FUELFLOW_ADD_CP");
void _near Calc_FuelFlow_Add_CP_v2(void) __asm__("CALC_FUELFLOW_ADD_CP_V2");
void _near Calc_FuelFlow_Add_CP_3(void) __asm__("CALC_FUELFLOW_ADD_CP_3");
void _near Reset_uVar1_980(void) __asm__("RESET_UVAR1_980");
void _near Reset_fuel_flow_add_ad_cp_9be(void) __asm__("RESET_FUEL_FLOW_ADD_AD_CP_9BE");
unsigned _near Calc_FuelFlow_Lgrd(unsigned tgt, unsigned cur) __asm__("CALC_FUELFLOW_LGRD");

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

void _near Reset_uVar1_980(void)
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
    case 5: Reset_uVar1_980(); break;
    case 6: Reset_fuel_flow_add_ad_cp_9be(); break;
    }
    ti_add_ad_cp_1 = multipied_r12_r13_UGT_r14_rets_r4(fuel_flow_add_ad_cp >> 4, c_iv_cp >> 5, n_C93C);
}
