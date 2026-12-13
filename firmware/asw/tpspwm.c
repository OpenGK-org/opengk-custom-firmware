/*
 * The throttle position as a PWM signal for the idle air control valve
 * (PWM channel 2 on P7.2, through an open-collector stage to connector pin
 * b33, "TPS PWM Out" in the 5WY19 schematic; a signal, not the valve's
 * drive) and the
 * transient torque loss. Replaces tpspwm.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

#define PP2 ZS_SFR16(PP2_F03C)            /* PWM channel 2 period (ESFR) */
#define PW2 ZS_SFR16(PW2_FE34)            /* PWM channel 2 pulse width */

#define IP_TQ_LOSS_TRANS IP3D(ip3d_tq_loss_trans_at__near)   /* over toil_gb_inter, n_32 */

/* tpspwm, the duty cycle in 1/10000H: 0 with a cam error (bits 0, 1), E8F5h
   above the wide-open position, CCCh (5 %) at idle (lv_ct bit 0), else
   5 % plus the throttle position between the idle output and wide open
   scaled to DC29h (86 %); PW2 its share of the PWM period */
static void calc_tps_pwm(void)
{
    unsigned d, n;

    if (lv_cam_err & (BIT(0) | BIT(1))) {
        tpspwm = 0;
    } else if (tps > c_tps_wot_tpspwm) {
        tpspwm = 0xE8F5;
    } else if (lv_ct & BIT(0)) {
        tpspwm = 0x0CCC;
    } else {
        d = Sat_Sub_U8(c_tps_wot_tpspwm, c_tps_is_out) & 0xFF;
        n = Sat_Sub_U8(tps, c_tps_is_out) & 0xFF;
        tpspwm = Mul_U16_Hi(Div_Frac_U16_Q16(n, d), 0xDC29) + 0x0CCC;
    }
    PW2 = (unsigned)((unsigned long)(PP2 + 1) * tpspwm >> 16);
}

void Calc_TPS_PWM(void) __attribute__((alias("calc_tps_pwm")));
/* (it called Calc_TPS_PWM and returned) */
void Call_Calc_TPS_PWM(void) __attribute__((alias("calc_tps_pwm")));

/* tq_loss_add: the acceleration, ECF and transient losses, each sum
   saturated; the transient loss (offset 8000h) from its map only with
   abs_def bit 4 set and the diagnosis inactive */
void Calc_TQ_Loss_Trans(void)
{
    if ((abs_def & BIT(4)) && !(lv_cdn_diag_maf_dif_ch_int & BIT(11)))
        tq_loss_trans = (int)(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TQ_LOSS_TRANS,
                                                                     toil_gb_inter, n_32) + 0x8000U);
    else
        tq_loss_trans = 0;
    tq_loss_add = Sat_Add_S16(Sat_Add_S16(tq_loss_acc, tq_loss_ecf), tq_loss_trans);
}
