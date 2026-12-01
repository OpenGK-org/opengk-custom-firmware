/*
 * EVAP tank-pressure noise rate-based monitor (IUMPR). Replaces noise.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"
#include "iumpr.h"

void Set_state_rbm_dtp_noise_2c2(void) __asm__("SET_STATE_RBM_DTP_NOISE_2C2");
void ClrBits_state_rbm_dtp_noise_2c8(void) __asm__("CLRBITS_STATE_RBM_DTP_NOISE_2C8");
void Calc_RBM_DTP_Noise(void) __asm__("CALC_RBM_DTP_NOISE");

#define BIT(n) (1U << (n))
#define state state_rbm_dtp_noise

void Set_state_rbm_dtp_noise_2c2(void)
{
    state = 0;
}

void ClrBits_state_rbm_dtp_noise_2c8(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once state_diagcp is 5 or more but not 0BH,
   bit 1 once lv_err_maf_tps_ratio_2 bit 13 is set, bit 2 always; the rate (iumpr.h). */
void Calc_RBM_DTP_Noise(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && (state_diagcp >= 5 && state_diagcp != 0x0B))
        state |= BIT(0);
    if (!(state & BIT(1)) && (lv_err_maf_tps_ratio_2 & BIT(13)))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_dtp_noise = iumpr_rate(ctr_comp_rbm_dtp_noise, ctr_cdn_rbm_dtp_noise);
}
