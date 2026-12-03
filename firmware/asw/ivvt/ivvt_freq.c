/*
 * The IVVT oil-control valves' PWM: the frequencies and the battery
 * voltage correction from the tables, the duty from the controller or the
 * hold table (master structure p_ivvt_cam_m: +0D4H the duty, +0D6H the
 * hold duty, +0EAH/+0ECH a tester's duty), and the hold PWM's divider
 * (ivvt_hpwm_div, from 24 MHz or 375 kHz by the frequency) and compare
 * value. Div_S32_Signed (misc_div.a66) takes its operands in R4:R5 and
 * R10:R11 (compiler issue 41). Replaces ivvt_freq.a66. Callers read no
 * registers afterwards beyond R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_IVVT_PWM_Freq(const unsigned *p) __asm__("CALC_IVVT_PWM_FREQ");
void Calc_IVVT_PWM_Freq_2(const unsigned *p) __asm__("CALC_IVVT_PWM_FREQ_2");
void IVVT_OCV_Meas_2(const unsigned *p) __asm__("IVVT_OCV_MEAS_2");
void Calc_IVVT_HPWM_Freq(void) __asm__("CALC_IVVT_HPWM_FREQ");

long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))), long d __attribute__((c166_regparam("R10"))))
    __asm__("DIV_S32_SIGNED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define CAM_M ZS_U16(p_ivvt_cam_m)
#define CAM_S ZS_U16(p_ivvt_cam_s)
#define DUTY(m) W((m) + 0xD4)
#define HOLD(m) W((m) + 0xD6)
#define INTAKE_M 0xCADAU
#define INTAKE_S 0xCBCAU
#define DIV ZS_U16(ivvt_hpwm_div)
#define RDY ZS_U8(ivvt_hpwm_rdy)
#define PW3 (*(volatile unsigned *)PW3_FE36__addr)

/* the frequencies and the correction factor */
static void tables(void)
{
    unsigned char t;

    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_vb_ivvtpwm), vb);
    ivvthpwm_frq = Get_IP_Word_2D_Table(CAL_AT(ip_frq_ivvthpwm));
    ivvtepwm_frq = Get_IP_Word_2D_Table(CAL_AT(ip_frq_ivvtpwm));
    t = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x45BE), tmag_ivvt);
    fac_cor_ivvtpwm = Mul_S16_Q7_Sat(Get_IP_Byte_2D_Table(CAL_AT(ip_fac_vb_ivvtpwm)), t);
}

void Calc_IVVT_PWM_Freq(const unsigned *p)
{
    unsigned m = CAM_M, s = CAM_S;

    HOLD(m) = 0x8000;
    tables();
    B(s + 0x12) = B(p[2]);
    B(s + 0x13) = B(p[3]);
    if (s == INTAKE_S)
        DUTY(m) = (unsigned)B(p[2]) << 8;
}

void Calc_IVVT_PWM_Freq_2(const unsigned *p)
{
    unsigned s = CAM_S;

    tables();
    B(s + 0x12) = Mul_S16_Q7_Sat(fac_cor_ivvtpwm, B(p[2]));
    B(s + 0x13) = Mul_S16_Q7_Sat(fac_cor_ivvtpwm, B(p[3]));
}

static unsigned hold_cmp(void)
{
    return (unsigned)((unsigned long)(unsigned)(DIV + 1) * ivvt_in_1_struct_hpwm_ivvt_ivvtpwm >> 16);
}

/* the hold PWM of the intake valve: a new frequency's divider, then the
   compare value (or, while adjusting, the PWM's period register) */
static void hold_pwm(unsigned m)
{
    unsigned f;

    if (m != INTAKE_M || TST(state_out_req, 11))
        return;
    f = ivvthpwm_frq;
    if (f != ZS_U16(ivvt_hpwm_frq_z)) {
        if (f < 5)
            return;
        ZS_U16(ivvt_hpwm_frq_z) = f;
        RDY = 0;
        if (f >= 0x16E) {
            DIV = (unsigned)Div_S32_Signed(0x016E3600L, (long)ivvthpwm_frq) - 1;
            ZS_U8(ivvt_hpwm_rng) = 0;
        } else {
            DIV = (unsigned)Div_S32_Signed(0x0005B8D8L, (long)ivvthpwm_frq) - 1;
            ZS_U8(ivvt_hpwm_rng) = 1;
        }
        ZS_U16(ivvt_hpwm_cmp_hold) = hold_cmp();
        RDY = 1;
    } else if (RDY) {
        ZS_U16(ivvt_hpwm_cmp_hold) = hold_cmp();
    } else if (hld_adj_ivvt_in_1) {
        PW3 = hold_cmp();
    } else {
        ZS_U16(ivvt_hpwm_cmp) = hold_cmp();
    }
}

void IVVT_OCV_Meas_2(const unsigned *p)
{
    unsigned m = CAM_M, s = CAM_S;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    if (ZS_U16(state_ivvt) == 2) {
        if (TST(lv_ct, 15) && B(s + 4) <= (unsigned char)sub_r12_13_ret_r4(B(p[0]), B(p[1]))) {
            unsigned h;
            unsigned x;

            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tmag_ivvt_1_ivvt), tmag_ivvt);
            Get_IP_Byte_X_Axis(CAL_AT(ldpm_vb_ivvtpwm), vb);
            h = ((const unsigned *)W(m + 0xC0))[ZS_U8(ip_idx)];
            x = Get_IP_Word_3D_Table(CAL_AT(ip_ivvthpwm));
            x = Sat_Add_S16_v2(x, W(m + 0xB4));
            x = Sat_Add_S16_v2(x, (unsigned)(int)(signed char)B(p[4]) << 8);
            x = Sat_Add_S16_v2(x, h - 0x8000);
            DUTY(m) = x;
            HOLD(m) = h;
        } else if (s == INTAKE_S) {
            DUTY(m) = (unsigned)B(s + 0x12) << 8;
        }
    } else if (B(m + 0xEA) == 0) {
        if (s == INTAKE_S)
            DUTY(m) = (unsigned)B(s + 0x12) << 8;
    } else {
        DUTY(m) = W(m + 0xEC);
    }
    hold_pwm(m);
}

void Calc_IVVT_HPWM_Freq(void)
{
    unsigned m = CAM_M, s = CAM_S;

    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    if (B(m + 0xEA) == 0) {
        if (TST(lv_act_cle_slv_ivvt, 0))
            DUTY(m) = (unsigned)ivvtpwm_cle_slv << 8;
        else if (s == INTAKE_S)
            DUTY(m) = (unsigned)B(s + 0x12) << 8;
    } else {
        DUTY(m) = W(m + 0xEC);
    }
    hold_pwm(m);
}
