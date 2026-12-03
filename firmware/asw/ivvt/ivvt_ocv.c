/*
 * IVVT: the oil-control valve's delays (from engine speed and oil
 * temperature) and the measurement of the cam's response time to a
 * position step (IVVT_OCV_Meas_1: when the transition state reaches 2 with
 * the cam held, the start position and time; when it reaches 3 and the cam
 * has moved by c_cam_dif_min_dly_ivvt, the time taken, per direction).
 * state_ivvt and state_ivvt_tran are read as words, as the assembly does.
 *
 * The step start also waits for RL6 to be 0: the slave record's own flag
 * at +65H when p_ivvt_cam_s is the bank's (0CBCAH), otherwise whatever its
 * caller (ivvt_cam_3.c) left in R6, so the C takes R6 as a parameter
 * (c166_regparam; still restored). Its parameter record (R12) holds two
 * pointers to the cam position bytes. Replaces ivvt_ocv.a66. Callers read
 * nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void IVVT_MesStep_d(void) __asm__("IVVT_MESSTEP_D");
void IVVT_MesStep_e(void) __asm__("IVVT_MESSTEP_E");
void Calc_IVVT_Delay(void) __asm__("CALC_IVVT_DELAY");
void IVVT_OCV_Meas_1(const unsigned *rec, unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("IVVT_OCV_MEAS_1");
int Abs_S16_Simple(int a) __asm__("ABS_S16_SIMPLE");

#define W(k) (*(unsigned *)(m + (k)))
#define B(k) (*(unsigned char *)(m + (k)))
#define ST      ZS_U16(state_ivvt)
#define ST_TRAN ZS_U16(state_ivvt_tran)

void IVVT_MesStep_d(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    B(0xA8) = 0;
    B(0xA7) = 0;
}

void IVVT_MesStep_e(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    B(0xA8) = 0;
    B(0xA7) = 0;
}

void Calc_IVVT_Delay(void)
{
    if (ST != 2)
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_2_ivvt), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_toil_1_ivvt), toil);
    if (ivvt_in_1_struct_ivvt_lv_inh_ivvt != 0)
        return;
    ivvt_in_struct_dly_ivvt_dly_adc_ivvt = Get_IP_Byte_3D_Table(CAL_AT(ip_dly_adc_ivvt_in));
    ivvt_in_struct_dly_ivvt_dly_rtd_ivvt = Get_IP_Byte_3D_Table(CAL_AT(ip_dly_rtd_ivvt_in));
}

void IVVT_OCV_Meas_1(const unsigned *rec, unsigned r6 __attribute__((c166_regparam("R6"))))
{
    unsigned m = ZS_U16(p_ivvt_cam_m);
    unsigned char rl6 = r6;

    if (B(0xA8) != (unsigned char)ST_TRAN) {
        unsigned t = ST_TRAN;

        if (t == 8 || t == 5 || t == 7 || t == 6)
            B(0xA7) = 0;
    }
    B(0xA8) = (unsigned char)ST_TRAN;
    if (ST != 2)
        return;
    if (B(0xA7) == 2 && W(0x34) == 3) {
        /* the start: the cam within the hysteresis of its target, still */
        if (ZS_U16(p_ivvt_cam_s) == 0xCBCA)
            rl6 = B(0x65);
        if (B(0x14) > (unsigned char)sub_r12_13_ret_r4(*(const unsigned char *)rec[0], c_cam_hys_ad_ivvt) ||
            rl6 == 0) {
            unsigned char x = Sat_Add_U8((unsigned char)sub_r12_13_ret_r4(*(const unsigned char *)rec[0],
                                                                          *(const unsigned char *)rec[1]),
                                         c_cam_hys_ad_ivvt);

            if (B(0x14) < x || rl6 != 0)
                goto out;
        }
        B(0xA6) = B(0x14);
        B(0xA9) = 1;
        W(0xAA) = t_dly_mes_ivvt;
    } else if (B(0xA9) != 0) {
        /* the end: moved far enough, the time taken for this direction */
        if (B(0xA7) == 3 && W(0x34) == 3 && B(0x64) == 0 && B(0x66) == 0) {
            if (Abs_S16_Simple((int)B(0x14) - (int)B(0xA6)) < (int)c_cam_dif_min_dly_ivvt)
                goto out;
            B(0xA9) = 0;
            if (W(0x36) == 1)
                B(0xA5) = Sat_HiByte_ff(t_dly_mes_ivvt - W(0xAA));
            else
                B(0xA4) = Sat_HiByte_ff(t_dly_mes_ivvt - W(0xAA));
        } else {
            B(0xA9) = 0;
        }
    }
out:
    B(0xA7) = (unsigned char)W(0x34);
}
