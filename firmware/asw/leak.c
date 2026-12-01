/*
 * EVAP small and large leak rate-based monitors (IUMPR). Replaces leak.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Set_state_rbm_leak_small_3d0(void) __asm__("SET_STATE_RBM_LEAK_SMALL_3D0");
void ClrBits_state_rbm_leak_small_3d6(void) __asm__("CLRBITS_STATE_RBM_LEAK_SMALL_3D6");
void Calc_RBM_Leak_Small(void) __asm__("CALC_RBM_LEAK_SMALL");
void Set_state_rbm_leak_large_46e(void) __asm__("SET_STATE_RBM_LEAK_LARGE_46E");
void ClrBits_state_rbm_leak_large_474(void) __asm__("CLRBITS_STATE_RBM_LEAK_LARGE_474");
void Calc_RBM_Leak_Large(void) __asm__("CALC_RBM_LEAK_LARGE");

#define BIT(n) (1U << (n))

void Set_state_rbm_leak_small_3d0(void)
{
    state_rbm_leak_small = 0;
}

void ClrBits_state_rbm_leak_small_3d6(void)
{
    state_rbm_leak_small &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once the leak
   diagnosis has run (lv_act_diagcps bit 1 or 2), bit 1 once a condition
   that excuses it is seen, bit 2 while lv_err_maf_tps_ratio_2 bit 14 is
   set; the rate (iumpr.h). */
void Calc_RBM_Leak_Small(void)
{
    unsigned char s;

    if (!(obd_sf & BIT(13)))
        return;
    s = state_rbm_leak_small;
    if (!(s & BIT(0)) && (lv_act_diagcps & (BIT(1) | BIT(2))))
        state_rbm_leak_small = s |= BIT(0);
    if (!(s & BIT(1)) &&
        ((lv_err_maf_tps_ratio_2 & BIT(13)) || (lv_cps_err & (BIT(6) | BIT(12) | BIT(13)))))
        state_rbm_leak_small = s |= BIT(1);
    state_rbm_leak_small = (lv_err_maf_tps_ratio_2 & BIT(14)) ? s | BIT(2) : s & ~BIT(2);
    rate_rbm_leak_small = iumpr_rate(ctr_comp_rbm_leak_small, ctr_cdn_rbm_leak_small);
}

void Set_state_rbm_leak_large_46e(void)
{
    state_rbm_leak_large = 0;
}

void ClrBits_state_rbm_leak_large_474(void)
{
    state_rbm_leak_large &= ~BIT(1);
}

/* The same for the large leak: bit 0 once lv_act_diagcps bit 0 is set, or
   lv_diagcp_cdn_nok bit 15 with a purge valve error (lv_cps_err bit 12 or
   13); bit 1 on lv_err_maf_tps_ratio_2 bit 13 or lv_cps_err bit 6. */
void Calc_RBM_Leak_Large(void)
{
    unsigned char s;

    if (!(obd_sf & BIT(13)))
        return;
    s = state_rbm_leak_large;
    if (!(s & BIT(0)) &&
        (((lv_diagcp_cdn_nok & BIT(15)) && (lv_cps_err & (BIT(12) | BIT(13)))) ||
         (lv_act_diagcps & BIT(0))))
        state_rbm_leak_large = s |= BIT(0);
    if (!(s & BIT(1)) && ((lv_err_maf_tps_ratio_2 & BIT(13)) || (lv_cps_err & BIT(6))))
        state_rbm_leak_large = s |= BIT(1);
    state_rbm_leak_large = (lv_err_maf_tps_ratio_2 & BIT(14)) ? s | BIT(2) : s & ~BIT(2);
    rate_rbm_leak_large = iumpr_rate(ctr_comp_rbm_leak_large, ctr_cdn_rbm_leak_large);
}
