/*
 * The engine roughness adaptation's preconditions (the lambda carrier
 * idle, the start and coolant temperatures and the intake temperature in
 * their windows, the pressure above its minimum, no cam, lambda, ignition
 * or crank fault, the adaptation not inhibited) and its state's check
 * (states 1-3 each with their own enable flag); and the misfire coding
 * without an immobiliser (lv_conf_mis bit 8, bl_mode_status_flags bit 4).
 *
 * All far; the predicates return a _Bool in USR0 (osc.c). Callers read
 * nothing else afterwards (tools/callers.py). Replaces sys_er.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

_Bool Calc_ER_Adapt_Precond(void) __asm__("CALC_ER_ADAPT_PRECOND");
_Bool Check_ER_Adapt_State(void) __asm__("CHECK_ER_ADAPT_STATE");
void Calc_Conf_Mis(void) __asm__("CALC_CONF_MIS");

#define TST(w, n) (((w) & (1U << (n))) != 0)

_Bool Calc_ER_Adapt_Precond(void)
{
    if (lam_bank_1_lam_up_lam_up_carrier & 1)
        return 0;
    if (tco_st <= c_tco_min_ad_fuel || tco_st >= c_tco_max_ad_fuel)
        return 0;
    if (tia_st <= c_tia_min_ad_fuel || tia_st >= c_tia_max_ad_fuel)
        return 0;
    if (tco >= c_tco_deac_ad_fuel || amp_ad <= c_amp_ad_min_ad_fuel)
        return 0;
    if (lv_cam_err & 0x140C)                        /* bits 2, 3, 10, 12 */
        return 0;
    if (TST(lv_lam_lim_1_err, 1) || (lv_dur_igc_0_err & 0xFF) || TST(lv_cps_err, 5))
        return 0;
    return !(lv_er_carb_b4 & 0x30);                 /* bits 4, 5 */
}

_Bool Check_ER_Adapt_State(void)
{
    switch (er_ad_state) {
    case 0:
        return 0;
    case 1:
        return TST(lv_lam_fd2c, 15);
    case 2:
        return TST(lv_ch, 4);
    case 3:
        return TST(lv_carb_err, 11);
    default:
        return 1;
    }
}

void Calc_Conf_Mis(void)
{
    if (c_conf_imob == 0) {
        _putbit(1, lv_conf_mis, 8);
        _putbit(1, bl_mode_status_flags, 4);
    }
}
