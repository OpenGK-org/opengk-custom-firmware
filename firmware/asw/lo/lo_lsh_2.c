/*
 * Front O2 sensor heater: init, state and PWM. Replaces lo_lsh_2.a66.
 * Callers read no registers afterwards (tools/callers.py); Log_Event_f95e
 * is called from the event table (evlog.h).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "evlog.h"

void Log_Event_f95e(void) __asm__("LOG_EVENT_F95E");
void Calc_LSH_Up_Init(void) __asm__("CALC_LSH_UP_INIT");
void Calc_LSH_Up_State(void) __asm__("CALC_LSH_UP_STATE");
void Calc_LSH_Up_PWM(void) __asm__("CALC_LSH_UP_PWM");

#define state     lsh_up_bank_1_state_lsh_up
#define v_efc     lsh_up_bank_1_v_efc_lsh_up
#define pwm       lsh_up_bank_1_lshpwm_up
#define pwm_share ZS_U16(g_f9c6)    /* the duty as a share of 493EH */

static void set_share(void)
{
    pwm_share = (unsigned)((unsigned long)((unsigned)pwm << 8) * 0x493E >> 16);
}

void Log_Event_f95e(void)
{
    ZS_U16(g_f95e) = 5;
    evlog(0x15);
}

/* With an O2 sensor configured (conf_lam): the sensor temperature at start
   from the coolant and intake air temperatures, the heater's effective
   voltage for it; the heater state to 1, the start logged, and the fast
   battery-voltage correction delay started when one is calibrated */
void Calc_LSH_Up_Init(void)
{
    unsigned char t, v;

    if (!conf_lam)
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_temp_ls_ini), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_tia_temp_ls_ini), tia);
    t = Get_IP_Byte_3D_Table(CAL_AT(ip_temp_ls_ini__tco__tia));
    temp_ls_ini = t;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_temp_ls_ini_v_efc_lsh_ini), t);
    v = Get_IP_Byte_2D_Table(CAL_AT(ip_v_efc_lsh_up_ini__temp_ls_ini));
    ZS_U8(lv_iga_c246) = v;
    v_efc = v;
    state = 1;
    ZS_U16(g_f98a) = 1;
    evlog(0x16);
    if (c_t_lshpwm_up_fast_vb_cor) {
        ZS_U8(g_c247) = c_t_lshpwm_up_fast_vb_cor;
        ZS_U16(g_f950) = 1;
    }
}

/* the heater state reset, the heater off */
void Calc_LSH_Up_State(void)
{
    ZS_U16(g_f98a) = 0;
    state = 0;
    lsh_up_bank_1_t_lsh_up = 0;
    lsh_up_bank_1_t_lsh_up_lim = 0;
    lsh_up_bank_1_t_lsh_up_tol = 0;
    v_efc = 0;
    pwm = 0;
    set_share();
}

/* the heater off */
void Calc_LSH_Up_PWM(void)
{
    v_efc = 0;
    pwm = 0;
    set_share();
}
