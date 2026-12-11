/*
 * Thermostat detection rate-based monitor (IUMPR). Replaces th_det.a66.
 * Callers read no registers afterwards (tools/callers.py); Queue_Diag_Thermostat
 * is also called from the timer table (evlog.h).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "iumpr.h"
#include "evlog.h"
#include "asw/th/th.h"
#include "bits.h"

void Queue_Diag_Thermostat(void) __asm__("QUEUE_DIAG_THERMOSTAT");

#define state state_rbm_th_det

void Start_Tmr_Thermostat(void)
{
    ZS_U16(tmr_thermostat) = 5;
}

void Queue_Diag_Thermostat(void)
{
    ZS_U16(tmr_thermostat) = 5;
    evlog(0x3F);
}

void Reset_state_rbm_th_det_746(void)
{
    state = 0;
    rate_rbm_th_det = 0xFFFF;
}

void ClrBits_state_rbm_th_det_750(void)
{
    state &= ~BIT(1);
}

/* With the monitor enabled (obd_sf bit 13): state bit 0 once the coolant
   temperature is above the thermostat opening without a pressure error
   (lv_err_pres_mwss bit 7), bit 1 once lv_er_carb_b4 bit 15 is set, bit 2
   always; the rate (iumpr.h). */
void Calc_RBM_Th_Det(void)
{
    if (!(obd_sf & BIT(13)))
        return;
    if (!(state & BIT(0)) && tco_sub_byte_1_ > c_tco_th_open && !(lv_err_pres_mwss & BIT(7)))
        state |= BIT(0);
    if (!(state & BIT(1)) && (lv_er_carb_b4 & BIT(15)))
        state |= BIT(1);
    state |= BIT(2);
    rate_rbm_th_det = iumpr_rate(ctr_comp_rbm_th_det, ctr_cdn_rbm_th_det);
}
