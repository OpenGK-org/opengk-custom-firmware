/*
 * Front O2 heater PWM output and the timers that queue its tasks. Replaces
 * lo_f0b6b24.a66. Set_LSH_Up_PWM is near (RET): lsh/lsh_dur.c calls it
 * with CALLA, in the same segment. The Queue_* functions are called from
 * the timer table, Task_LSH_Up_PWM from the event table (evlog.h); callers
 * read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "evlog.h"
#include "asw/lo/lo.h"

void Task_LSH_Up_PWM(void) __asm__("TASK_LSH_UP_PWM");
void Queue_LSH_Up_Loop(void) __asm__("QUEUE_LSH_UP_LOOP");
void Queue_LSH_Up_PWM(void) __asm__("QUEUE_LSH_UP_PWM");

#define lshpwm_up lsh_up_bank_1_lshpwm_up
#define v_efc     lsh_up_bank_1_v_efc_lsh_up

void Task_LSH_Up_PWM(void)
{
    Set_LSH_Up_PWM();
}

void Queue_LSH_Up_Loop(void)
{
    ZS_U16(tmr_lsh_up_loop) = 1;
    evlog(0x16);
}

/* the event once the delay counter at C247H, counted down here, has not
   run out yet (the counter wraps below 0) */
void Queue_LSH_Up_PWM(void)
{
    unsigned char c = ZS_U8(t_lshpwm_up_fast_vb_cor);

    ZS_U8(t_lshpwm_up_fast_vb_cor) = c - 1;
    if (!c)
        return;
    ZS_U16(tmr_lsh_up_pwm) = 1;
    evlog(0x17);
}

/* the heater duty: (effective voltage / battery voltage)^2 as a byte
   ratio, times the calibrated factor (Q7), plus the calibrated offset
   (signed), clamped to a byte; and at F9C6H the same as a share of 493EH */
void _near Set_LSH_Up_PWM(void)
{
    unsigned r;

    r = Div_Ratio_U8_Sat((unsigned)v_efc * v_efc, (unsigned)vb * vb) & 0xFF;
    lshpwm_up = (unsigned char)Mul_S16_Q7_Sat(r, c_fac_v_efc_lsh_up_as);
    lshpwm_up = (unsigned char)Add_Clamp_U8(lshpwm_up, (unsigned)(int)c_lshpwm_as);
    ZS_U16(lshpwm_up_cmp) = (unsigned)((unsigned long)((unsigned)lshpwm_up << 8) * 0x493E >> 16);
}
