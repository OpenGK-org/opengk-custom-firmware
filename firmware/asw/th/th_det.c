/*
 * Thermostat detection rate-based monitor (IUMPR). Replaces th_det.a66.
 * Callers read no registers afterwards (tools/callers.py); Log_Event_f97e
 * is also called from the event table (evlog.h).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "iumpr.h"
#include "evlog.h"

void Set_Df97e_702(void) __asm__("SET_DF97E_702");
void Log_Event_f97e(void) __asm__("LOG_EVENT_F97E");
void Reset_state_rbm_th_det_746(void) __asm__("RESET_STATE_RBM_TH_DET_746");
void ClrBits_state_rbm_th_det_750(void) __asm__("CLRBITS_STATE_RBM_TH_DET_750");
void Calc_RBM_Th_Det(void) __asm__("CALC_RBM_TH_DET");

#define BIT(n) (1U << (n))
#define state state_rbm_th_det

void Set_Df97e_702(void)
{
    ZS_U16(diag_f97e) = 5;
}

void Log_Event_f97e(void)
{
    ZS_U16(diag_f97e) = 5;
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
