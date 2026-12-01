/*
 * Rear O2 sensor heater: start, PWM and closed-loop control. Replaces
 * lo_lsh.a66. Callers read no registers afterwards (tools/callers.py);
 * Log_Event_f62c is called from the event table (evlog.h).
 */
#include "zone_syms.h"
#include "evlog.h"

void Log_Event_f62c(void) __asm__("LOG_EVENT_F62C");
void LSH_Down_Heater_Start(void) __asm__("LSH_DOWN_HEATER_START");
void Calc_LSH_Down_PWM(void) __asm__("CALC_LSH_DOWN_PWM");
void Calc_LSH_Down_Ctl(void) __asm__("CALC_LSH_DOWN_CTL");

#define state      lam_bank_1_lsh_down_struct_state_lsh_down
#define t_prev     lam_bank_1_lsh_down_struct_t_lsh_down_prev
#define t_lim      lam_bank_1_lsh_down_struct_t_lshpwm_down_lim
#define pwm        lam_bank_1_lsh_down_struct_lshpwm_down
#define fac_ctl    lam_bank_1_lsh_down_struct_fac_lshpwm_down_ctl
#define pwm_share  ZS_U16(lv_ivvt_f9c8)    /* the duty as a share of 493EH */

static void set_share(void)
{
    pwm_share = (unsigned)((unsigned long)((unsigned)pwm << 8) * 0x493E >> 16);
}

void Log_Event_f62c(void)
{
    evlog(0x18);
}

/* with the catalyst diagnosis configured: log the start, the heater state
   to 1 */
void LSH_Down_Heater_Start(void)
{
    if (conf_cat_eff != 1)
        return;
    ZS_U16(g_f95e) = 5;
    evlog(0x15);
    state = 1;
    t_prev = 0;
}

/* the heater off */
void Calc_LSH_Down_PWM(void)
{
    ZS_U16(g_f95e) = 0;
    state = 0;
    t_prev = 0;
    pwm = 0;
    set_share();
}

/* the controller reset: factor 1.0, the heater off */
void Calc_LSH_Down_Ctl(void)
{
    fac_ctl = 0x8000;
    t_prev = 0;
    t_lim = 0;
    pwm = 0;
    set_share();
}
