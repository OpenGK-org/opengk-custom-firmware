/*
 * Front O2 sensor heater: init, state and PWM. Replaces lo_lsh_2.a66.
 * Callers read no registers afterwards (tools/callers.py); Queue_LSH_Down
 * is called from the timer table (evlog.h).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "evlog.h"
#include "asw/lo/lo.h"

void Queue_LSH_Down(void) __asm__("QUEUE_LSH_DOWN");

#define state     lsh_up_bank_1_state_lsh_up
#define v_efc     lsh_up_bank_1_v_efc_lsh_up
#define pwm       lsh_up_bank_1_lshpwm_up
#define pwm_share ZS_U16(lshpwm_up_cmp)    /* the duty as a share of 493EH */

static void set_share(void)
{
    pwm_share = (unsigned)((unsigned long)((unsigned)pwm << 8) * 0x493E >> 16);
}

void Queue_LSH_Down(void)
{
    ZS_U16(tmr_lsh_down) = 5;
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
    ZS_U8(v_efc_lsh_up_ini) = v;
    v_efc = v;
    state = 1;
    ZS_U16(tmr_lsh_up_loop) = 1;
    evlog(0x16);
    if (c_t_lshpwm_up_fast_vb_cor) {
        ZS_U8(t_lshpwm_up_fast_vb_cor) = c_t_lshpwm_up_fast_vb_cor;
        ZS_U16(tmr_lsh_up_pwm) = 1;
    }
}

/* the heater state reset, the heater off */
void Calc_LSH_Up_State(void)
{
    ZS_U16(tmr_lsh_up_loop) = 0;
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
