/*
 * The IVVT hold adaptations, on the master cam structure (p_ivvt_cam_m):
 * the hold duty's adaptation (+0B4H, its result +0B6H) while the cam is
 * held, with its measurement flags (+0BAH measuring off, +0BBH restart,
 * +0BCH a step counter, +0BEH enabled), the hold integrator (+0B8H) and
 * the cycle and time counters (+0ACH/+0AEH/+0B0H); and the hold PWM's
 * adaptation from the cam's response time (+0C6H the 32-bit time at the
 * step, +0CAH/+0CCH the results, +0CEH-+0D3H its state). Arguments: the
 * cam's set point and limits (pointers at p[0]/p[1]) and a table (p[2],
 * p[3]: page offset and page). Calc_CtrlModule_Voltage (misc_div.a66) is
 * an unsigned 32/32 division in R4:R5 and R10:R11 (compiler issue 41).
 * Replaces ivvt_hold.a66. Callers read no registers afterwards beyond
 * R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void IVVT_MesStep_a(void) __asm__("IVVT_MESSTEP_A");
void IVVT_MesStep_b(void) __asm__("IVVT_MESSTEP_B");
void Calc_IVVT_CamAd_Hold(const unsigned *p) __asm__("CALC_IVVT_CAMAD_HOLD");
void Nop_aef6c(const unsigned *p) __asm__("NOP_AEF6C");
void Calc_IVVT_HPWM_Adapt(const unsigned *p) __asm__("CALC_IVVT_HPWM_ADAPT");

unsigned long Calc_CtrlModule_Voltage(unsigned long n __attribute__((c166_regparam("R4"))),
                                      unsigned long d __attribute__((c166_regparam("R10"))))
    __asm__("CALC_CTRLMODULE_VOLTAGE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define MB(o) B(m + (o))
#define MW(o) W(m + (o))
#define SB(o) B(s + (o))
#define INTAKE_S 0xCBCAU
#define T_NOW t_dly_mes_ivvt
#define CYC_MIN ZS_U16(lv_ivvt_c582)
#define DUTY_STEP ZS_U16(lv_ivvt_c584)
#define T_RESP ZS_U32(lv_ivvt_c586)

/* the adaptations run with the cam held, not cold at low speed */
static int hold_cond(void)
{
    return ZS_U16(state_ivvt) == 2 && (toil <= c_toil_max_ivvthpwm_ad || n_32 >= c_n_32_min_ivvthpwm_ad);
}

static unsigned uabs(int x)
{
    return x < 0 ? -(unsigned)x : (unsigned)x;
}

void IVVT_MesStep_a(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    MB(0xBB) = 1;
    MB(0xBA) = 1;
    MW(0xB0) = 0xFFFF;
}

void IVVT_MesStep_b(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    MB(0xBB) = 1;
    MB(0xBA) = 1;
    MW(0xB8) = 0;
    MW(0xB4) = 0;
    MW(0xB0) = 0xFFFF;
}

/* the hold duty's step from the cam's speed (+40H) and the oil temperature */
static unsigned duty_step(unsigned m)
{
    return Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(0x4568), (unsigned char)uabs(MW(0x40)), toil);
}

void Calc_IVVT_CamAd_Hold(const unsigned *p)
{
    unsigned m = ZS_U16(p_ivvt_cam_m), s = ZS_U16(p_ivvt_cam_s);
    unsigned r7 = 0;

    if (MB(0xBE) == 0) {
        if (hold_cond())
            MB(0xBE) = 1;
    } else if (!hold_cond()) {
        MB(0xBA) = 1;
        MB(0xBB) = 1;
        MW(0xB8) = 0;
        MW(0xB4) = 0;
        MW(0xB0) = 0xFFFF;
        MB(0xBE) = 0;
    }
    if (MB(0xBE) != 0) {
        if (MB(0xBB) == 0) {
            if (Abs_S16(MW(0x38)) > c_cam_hys_rst_adh_ivvt && MW(0x36) != 0)
                MB(0xBB) = 1;
            else if (MB(0xBD) == 0 && TST(lv_act_cle_slv_ivvt, 9))
                MB(0xBB) = 1;
            else if (uabs(MW(0xB8)) >= c_cam_dif_int_adh_rest_ivvt && lc_ena_adh_rest_ivvt)
                MB(0xBB) = 1;
        }
        if (SB(0x0C) != 0 && Abs_S16(MW(0x3A)) <= c_cam_hys_adh_ivvt && MB(0xE6) == 0
            && SB(4) < (unsigned char)sub_r12_13_ret_r4(B(p[0]), B(p[1]))) {
            if (MB(0xBB) != 0) {                /* (re)start a measurement */
                if (MB(0xBA) != 0) {
                    MB(0xBA) = 0;
                    MW(0xB8) = 0;
                    MB(0xBC) = 0;
                    MW(0xB6) = 0;
                    MW(0xB4) = 0;
                    MW(0xAC) = 0;
                    MW(0xAE) = 0xFFFF;
                    MW(0xB0) = T_NOW;
                }
            } else {
                MB(0xBA) = 1;
                MW(0xB4) = 0;
                if (lc_ena_adh_rest_ivvt && T_NOW - MW(0xB0) >= 0x14) {
                    MW(0xB8) = Sat_Add_S16(MW(0xB8), Mul_S16_Sat16(MW(0x3A), T_NOW - MW(0xB0)));
                    MW(0xB0) = T_NOW;
                }
            }
        } else {
            MB(0xBA) = 1;
            MW(0xB8) = 0;
            MW(0xB4) = 0;
            MW(0xB0) = T_NOW;
        }
        CYC_MIN = Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(0x4554), n_32, toil);
        if (MB(0xBA) == 0 && MW(0xAC) >= CYC_MIN) {
            if ((unsigned char)subtract_r12_r13_negate_if_not_rets_r4(MB(0x14), SB(4)) <= 2
                || (MW(0x3A) >> 15) != (MW(0xB2) >> 15)) {
                /* settled or crossed: the result */
                unsigned t = Get_IP_Word_2D_Table_DWord_YWord(IP2D(0x4560), MW(0x3A) + 0xA0);

                if ((int)MW(0xB4) >= 0)
                    MW(0xB6) = Sat_Sub_S16_Min(MW(0xB4), t);
                else
                    MW(0xB6) = Sat_Add_U16(t, MW(0xB4));
                MB(0xBA) = 1;
                MB(0xBB) = 0;
                MW(0xB4) = 0;
                MW(0xB8) = 0;
                MW(0xB0) = T_NOW;
            } else if (MW(0x34) == 3) {
                unsigned char g;

                Get_IP_Word_Y_Axis(CAL_AT(ldpm_cam_dif_ivvt), MW(0x3A) + 0xA0);
                g = Get_IP_Byte_2D_Table(p[2], p[3]);
                if (MB(0xBC) < g) {
                    MB(0xBC)++;
                } else {
                    unsigned v = duty_step(m);

                    if (MB(0x14) > SB(4))
                        MW(0xB4) = Sat_Add_U16(v, MW(0xB4));
                    else
                        MW(0xB4) = Sat_Sub_S16_Min(MW(0xB4), v);
                    MB(0xBC) = 0;
                }
            } else if (MW(0x36) == 0) {
                if (MB(0x14) > SB(4)) {
                    if (s == INTAKE_S)
                        r7 = SB(0x10);
                    if (T_NOW - MW(0xAE) >= r7) {
                        MW(0xB4) = Sat_Add_U16(duty_step(m), MW(0xB4));
                        MW(0xAE) = T_NOW;
                    }
                } else {
                    if (s == INTAKE_S)
                        r7 = SB(0x11);
                    if (T_NOW - MW(0xAE) >= r7) {
                        MW(0xB4) = Sat_Sub_S16_Min(MW(0xB4), duty_step(m));
                        MW(0xAE) = T_NOW;
                    }
                }
            }
        }
        if (MB(0xBA) == 0) {
            if (MW(0xAC) >= (unsigned)(c_cyc_max_adh_ivvt + CYC_MIN)) {
                MB(0xBB) = 0;
                MW(0xB4) = 0;
                MB(0xBA) = 1;
                MW(0xB8) = 0;
                MW(0xB0) = T_NOW;
            } else {
                MW(0xAC)++;
            }
        }
    }
    MW(0xB2) = MW(0x3A);
    MB(0xBD) = TST(lv_act_cle_slv_ivvt, 9);
}

void Nop_aef6c(const unsigned *p)
{
    B(ZS_U16(p_ivvt_cam_m) + 0xD0) = B(p[0]);
}

/* the cam's response time (since the step, the 32-bit timer at +4)
   scaled by the step's size, as a duty in percent (+0CAH) and the
   duty's correction (+0CCH) */
static void response(unsigned m, unsigned s)
{
    unsigned long t0 = *(unsigned long *)(m + 0xC6), t1 = *(unsigned long *)(m + 4);
    unsigned r7;

    if (t0 == t1) {
        r7 = 0;
    } else {
        unsigned long q;

        if (t0 > t1)
            T_RESP = (0xFFFFFFFFUL - (t0 - 1)) + t1;
        else
            T_RESP = t1 - t0;
        q = Calc_CtrlModule_Voltage(
            MulAdd_U32_Sat(0x0002DC6CUL, (unsigned char)subtract_r12_r13_negate_if_not_rets_r4(MB(0x14), MB(0xD0))),
            T_RESP);
        r7 = (unsigned char)Sat_HiByte_ff(Sel_Ovf_U16((unsigned)q, (unsigned)(q >> 16)));
    }
    DUTY_STEP = Get_Word_2D_Table_DWord_YByte(IP2D(0x4578), (unsigned char)r7);
    if (s == INTAKE_S) {
        if (MB(0x14) > MB(0xD0)) {
            MW(0xCA) = r7;
        } else {
            MW(0xCA) = -r7;
            DUTY_STEP = -DUTY_STEP;
        }
    }
    MW(0xCC) = DUTY_STEP;
    MB(0xCE) = 0;
}

void Calc_IVVT_HPWM_Adapt(const unsigned *p)
{
    unsigned m = ZS_U16(p_ivvt_cam_m), s = ZS_U16(p_ivvt_cam_s);

    if (MB(0xD3) == 0) {
        if (hold_cond())
            MB(0xD3) = 1;
    } else if (!hold_cond()) {
        MB(0xCE) = 0;
        MB(0xD3) = 0;
    }
    if (MB(0xD3) == 0)
        return;
    if (MB(0xCE) == 0) {
        if (MB(0xD1) == 1 && MW(0x34) == 2) {   /* the step: start timing */
            MB(0xCE) = 1;
            MW(0xC6) = MW(4);
            MW(0xC8) = MW(6);
            MB(0xD0) = MB(0x14);
            MB(0xCF) = 0;
            MW(0xCC) = 0;
        }
    } else if (MW(0x34) == 3 && MB(0xCF) >= Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x4580), n_32)) {
        response(m, s);
    } else if (MB(0xBA) != 0 && MW(0x34) == 2) {
        unsigned r7 = 0;
        int ok;

        if (s == INTAKE_S)
            r7 = MB(0x65);
        if (MB(0x14) <= (unsigned char)sub_r12_13_ret_r4(B(p[0]), c_cam_hys_ad_ivvt) && r7 != 0) {
            ok = 1;
        } else {
            unsigned char u = Sat_Add_U8(B(p[1]), c_cam_hys_ad_ivvt);

            ok = MB(0x14) >= (unsigned char)sub_r12_13_ret_r4(B(p[0]), u) && r7 == 0;
        }
        if (ok && SB(4) <= (unsigned char)sub_r12_13_ret_r4(B(p[0]), c_cam_hys_ad_ivvt)) {
            if (MB(0xCF) < 0xFF)
                MB(0xCF)++;
        } else {
            MB(0xCE) = 0;
        }
    } else {
        MB(0xCE) = 0;
    }
    MB(0xD1) = (unsigned char)MW(0x34);
}
