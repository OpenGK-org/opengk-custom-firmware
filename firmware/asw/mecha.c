/*
 * Canister purge solenoid mechanical rate-based monitor (IUMPR). Replaces mecha.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Set_state_rbm_cps_mecha_34c(void) __asm__("SET_STATE_RBM_CPS_MECHA_34C");
void ClrBits_state_rbm_cps_mecha_352(void) __asm__("CLRBITS_STATE_RBM_CPS_MECHA_352");
void Calc_RBM_CPS_Mecha(void) __asm__("CALC_RBM_CPS_MECHA");

#define BIT(n) (1U << (n))
#define state state_rbm_cps_mecha

void Set_state_rbm_cps_mecha_34c(void)
{
    state = 0;
}

void ClrBits_state_rbm_cps_mecha_352(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once lv_diagcp_cdn_nok bit 13 or 14 is set,
   bit 1 once lv_err_maf_tps_ratio_2 bit 13 is, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_CPS_Mecha(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (lv_diagcp_cdn_nok & (BIT(13) | BIT(14))))
        state |= BIT(0);
    if (!(state & BIT(1)) && (lv_err_maf_tps_ratio_2 & BIT(13)))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_cps_mecha = iumpr_rate(ctr_comp_rbm_cps_mecha, ctr_cdn_rbm_cps_mecha);
}
