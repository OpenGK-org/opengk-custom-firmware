/*
 * The IVVT oil-control valve's PWM. IVVT_MesStep_c (the intake cam's
 * measurement step c: the master structure's word at +36H set while the
 * slave is the intake's 0CBCAH, its byte at +68H cleared, then the hold
 * base for the intake structure 0CADAH) and Calc_IVVT_HPWM_Base (the oil
 * temperature's axis, then, unless the intake's control is inhibited, the
 * hold delay t_dly_add_ivvt_in). Set_IVVT_PWM_State (the master
 * structure at p_ivvt_cam_m reset) and Ctl_IVVT_OCV_PWM (with the cam
 * control's parameter block at R12: +0/+2 the addresses of the set point
 * and actual bytes, +4 ... +1EH the tables as page offset and page). The
 * master structure (m, words and bytes by offset) keeps the controller:
 * +0A0H active (started once state_ivvt is 2 within the end position's
 * speed c_n_di_cam_ctl_end_psn_ivvt, stopped above it plus the
 * hysteresis), the T1 times at +4, +24H, +28H, +2CH, +30H (Read_T1_Extended),
 * the 50-sample position history at +6EH (index +69H), the model position
 * +5EH/+60H and its steps, the adjustment state +36H (0 none, 1 up,
 * 2 down) and the measurement state +34H, the pulse sum +52H against
 * c_t_sum_if_min_ivvt, and the slave structure's (p_ivvt_cam_s) duty bytes
 * at +0FH. For the intake (0CADAH) the CAPCOM channel 16's interrupt
 * (CC16IC, an ESFR) is held off (low byte 0) while ivvt_cc16_a/_b and
 * the PWM's hold request, period and duty (ivvt_epwm_*) change, and
 * re-armed (0CEH: enabled, level 3, group 2); CCM4's channel 16 is
 * switched off with it.
 *
 * All far; callers read nothing (tools/callers.py). Replaces
 * ivvt_pwm.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "bits.h"
#include "cal.h"
#include "rt.h"
#include "asw/ivvt/ivvt.h"
#include "asw/misc/misc.h"
#include "asw/sys/sys.h"

#define U8 ZS_U8
#define U16 ZS_U16
#define INTAKE 0xCADAU                                      /* ivvt_in_1_struct */
#define SLAVE_IN 0xCBCAU
#define B(o) (m[(o)])
#define W(o) (*(unsigned *)(m + (o)))
#define SW(o) (*(int *)(m + (o)))
#define L(o) (*(unsigned long *)(m + (o)))
#define SB(o) (s[(o)])
#define TAB(o) c[(o) / 2], c[(o) / 2 + 1]                   /* a table's page offset and page in the block */
#define SET_PT (*(const unsigned char *)c[0])
#define ACT_PT (*(const unsigned char *)c[1])
#define ABS(x) ((x) < 0 ? -(unsigned)(x) : (unsigned)(x))

/* the CC16 interrupt held off while its variables change */
#define CC16_OFF()                                                  \
    do {                                                            \
        _bfld(CCM4, 0x0F, 0);                                       \
        _bfld(CC16IC, 0xFF, 0);                                     \
    } while (0)
#define CC16_ON() _bfld(CC16IC, 0xFF, 0xCE)

void IVVT_MesStep_c(void)
{
    unsigned char *m = (unsigned char *)ZS_U16(p_ivvt_cam_m);

    if (ZS_U16(p_ivvt_cam_s) == 0xCBCA)
        *(unsigned *)(m + 0x36) = 1;
    m[0x68] = 0;
    if ((unsigned)m == INTAKE)
        Calc_IVVT_HPWM_Base();
}

void Calc_IVVT_HPWM_Base(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_toil_1_ivvt), ZS_U8(toil));
    if (ZS_U8(ivvt_in_1_struct_ivvt_lv_inh_ivvt) == 0)
        ZS_U8(t_dly_add_ivvt_in) = Get_IP_Byte_2D_Table(CAL_AT(ip_t_dly_add_ivvt_in));
}

static void clear(unsigned char *m)
{
    W(0x3A) = 0;
    W(0x38) = 0;
    W(0x52) = 0;
    W(0x5A) = 0;
    W(0x56) = 0;
    W(0x50) = 0;
    W(0x48) = 0;
    W(0x4E) = 0;
    W(0x5C) = 0;
    L(0x2C) = 0;
    W(0x46) = 0;
    L(0x30) = 0;
    L(0x28) = 0;
    W(0x42) = 0;
    W(0x3C) = 0;
    W(0x3E) = 0;
}

static void cc16_reset(void)
{
    CC16_OFF();
    U8(ivvt_cc16_a) = 0;
    U8(ivvt_cc16_b) = 1;
    CC16_ON();
}

void Set_IVVT_PWM_State(void)
{
    unsigned char *m = (unsigned char *)U16(p_ivvt_cam_m);

    B(0x68) = 0;
    clear(m);
    if ((unsigned)m == INTAKE) {
        cc16_reset();
        U16(ivvt_in_1_struct_ctl_ivvt_state_ivvt_pwm) = 1;
    }
    PUTFLAG(0, lv_act_ctl_ivvt);
    B(0xA1) = 0;
    B(0xA0) = 0;
}

void Ctl_IVVT_OCV_PWM(const unsigned *c)
{
    unsigned char *m = (unsigned char *)U16(p_ivvt_cam_m);
    unsigned char *s = (unsigned char *)U16(p_ivvt_cam_s);
    unsigned r, a, d, q;
    unsigned char i, b;
    _Bool aligned;

    if (B(0xA0) == 0) {
        if (U16(state_ivvt) == 2 && U8(n_32) <= c_n_di_cam_ctl_end_psn_ivvt) {
            B(0xA0) = 1;
            B(0x6C) = 1;
            W(0x60) = W(0x5E) = (unsigned)SET_PT << 8;
            B(0x6D) = SET_PT;
            for (i = 0; i < 0x32; i++)
                m[0x6E + i] = SET_PT;
            if ((unsigned)s == SLAVE_IN)
                W(0x36) = 1;
            W(0x34) = 0;
            W(0x4A) = 0x8001;
            B(0x69) = 0;
            W(0x62) = 0;
            PUTFLAG(1, lv_act_ctl_ivvt);
        }
    } else if (U16(state_ivvt) != 2
               || (unsigned char)Sat_Add_U8(c_n_di_cam_ctl_end_psn_ivvt, c_n_hys_cam_ctl_end_psn_ivvt) <= U8(n_32)) {
        B(0xA0) = 0;
        if (U16(state_ivvt) == 0 || U16(state_ivvt) == 3
            || (unsigned char)Sat_Add_U8(c_n_di_cam_ctl_end_psn_ivvt, c_n_hys_cam_ctl_end_psn_ivvt) <= U8(n_32)) {
            if ((unsigned)s == SLAVE_IN)
                W(0x36) = 1;
            W(0x34) = 0;
            clear(m);
            if ((unsigned)m == INTAKE)
                cc16_reset();
        } else if (U16(state_ivvt_tran) == 8 || U16(state_ivvt_tran) == 5) {
            if ((unsigned)s == SLAVE_IN)
                W(0x36) = 1;
            W(0x34) = 0;
        }
        PUTFLAG(0, lv_act_ctl_ivvt);
        B(0xA1) = 0;
    }
    if (B(0xA0) == 0)
        goto out;

    if ((unsigned)m == INTAKE) {
        if (U8(ivvt_hld_edge) == 0 && U8(hld_adj_ivvt_in_1) != 0) {
            U8(ivvt_in_1_struct_ctl_ivvt_lv_hld_req_ivvt) = 1;
            U16(ivvt_in_1_struct_ctl_ivvt_t_stop_ivvt) = U16(t_stop_adj_ivvt_in_1);
            U16(ivvt_pwm_frq_z) = U16(ivvt_epwm_frq);
            U8(ivvt_hld_edge) = U8(hld_adj_ivvt_in_1) != 0;
        } else {
            U8(ivvt_in_1_struct_ctl_ivvt_lv_hld_req_ivvt) = 0;
        }
    }
    Read_T1_Extended(m + 0x30);

    /* the model's step */
    if (B(0x66) != 0 || W(0x36) == 0) {
        if (B(0x66) != 0) {
            W(0x4A) = -Sat_Sub_U16(W(0x4C), Div_U32_U16_Round(L(0x28) - L(0x2C), 0x75));
            W(0x46) = 0;
        } else {
            W(0x46) = W(0x44);
        }
        W(0x4A) = Sat_Sub_S16_Min(SW(0x4A), Div_U32_U16_Round(L(0x30) - L(0x28), 0x75));
        L(0x28) = L(0x30);
        W(0x5E) = (unsigned)B(0x6D) << 8;
    } else {
        W(0x4A) = Sat_Sub_S16_Min(W(0x4C), Div_U32_U16_Round(L(0x04) - L(0x2C), 0x75));
        if (SW(0x4A) < 0) {
            W(0x5C) = -W(0x4A);
            W(0x4A) = 0;
        } else {
            W(0x5C) = 0;
        }
        if (SW(0x3E) > 0) {
            if (SW(0x44) > 0) {
                if (SW(0x44) > SW(0x3E)) {
                    W(0x48) = W(0x44) - W(0x3E);
                    W(0x4E) = 0;
                } else {
                    W(0x4E) = W(0x3E) - W(0x44);
                    W(0x48) = 0;
                }
            } else {
                W(0x4E) = W(0x3E);
                W(0x48) = W(0x44);
            }
        } else if (SW(0x44) < 0) {
            if (SW(0x44) < SW(0x3E)) {
                W(0x48) = W(0x44) - W(0x3E);
                W(0x4E) = 0;
            } else {
                W(0x4E) = W(0x3E) - W(0x44);
                W(0x48) = 0;
            }
        } else {
            W(0x4E) = W(0x3E);
            W(0x48) = W(0x44);
        }
        a = ABS(SW(0x4E));
        if (a > W(0x5C)) {
            if ((unsigned)s == SLAVE_IN) {
                if (SW(0x4E) > 0) {
                    W(0x5E) = Sat_Add_U16_FFFF(W(0x5E), Div_Frac_U16_Q16(W(0x5C) >> 2, W(0x54)));
                    if (B(0x5F) > B(0x6D))
                        W(0x5E) = (unsigned)B(0x6D) << 8;
                } else {
                    W(0x5E) = Sat_Sub_U16(W(0x5E), Div_Frac_U16_Q16(W(0x5C) >> 2, W(0x54)));
                    if (B(0x5F) < B(0x6D))
                        W(0x5E) = (unsigned)B(0x6D) << 8;
                }
            }
            W(0x46) = W(0x48);
        } else {
            W(0x5E) = (unsigned)B(0x6D) << 8;
            r = W(0x5C) - a;
            if (W(0x48) == 0)
                W(0x46) = 0;
            else if (SW(0x48) > 0)
                W(0x46) = Sat_Sub_U16(W(0x48), r);
            else
                W(0x46) = -Sat_Sub_U16(-W(0x48), r);
        }
    }

    /* the history and the cam's position error */
    if (B(0x69) >= 0x31)
        B(0x69) = 0;
    else
        B(0x69)++;
    m[0x6E + B(0x69)] = B(0x5F);
    B(0x6D) = SB(4);
    if ((unsigned)s == SLAVE_IN)
        W(0x38) = Clamp_S16(Sat_Sub_S16_v2(SB(4), B(0x5F)), -0xA0, 0xA0);
    if (W(0x38) != 0) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_2_ivvt), U8(n_32));
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_toil_1_ivvt), U8(toil));
        if (SW(0x38) > 0) {
            B(0x6A) = 0;
            W(0x54) = Get_IP_Word_3D_Table(TAB(0x10));
        } else {
            B(0x6A) = 1;
            W(0x54) = Get_IP_Word_3D_Table(TAB(0x14));
        }
        W(0x3E) = MulDiv_S16_Sat(W(0x38) << 6, W(0x54), 0x1000);
    } else {
        W(0x3E) = 0;
    }
    b = B(0x6A) ? SB(0x10) : SB(0x11);
    B(0x6B) = b < 0x32 ? b : 0x32;

    /* the position the model had the delay ago */
    q = Div_U32_U16_Round((L(0x04) - L(0x24)) << 8, 0x753);
    r = Div_U32_U16_Round((unsigned)B(0x6B) << 8, q);
    if (r > 0x31)
        r = 0x31;
    if (B(0x69) < (unsigned char)r)
        r = B(0x69) - (unsigned char)r + 0x32;
    else
        r = B(0x69) - (unsigned char)r;
    r = m[0x6E + (unsigned char)r];
    W(0x62) = Div_Frac_U16_Q16(Div_U32_U16_Round((L(0x04) - L(0x24)) >> 2, 0x75), W(0x54));
    if (B(0x61) > r) {
        if (B(0x61) - r > B(0x63))
            W(0x60) -= W(0x62);
        else
            W(0x60) = r << 8;
    } else {
        if (r - B(0x61) > B(0x63))
            W(0x60) += W(0x62);
        else
            W(0x60) = r << 8;
    }
    B(0x67) = B(0x67) == 0;
    if ((unsigned)s == SLAVE_IN) {
        W(0x40) = Clamp_S16(Sat_Sub_S16_v2(B(0x14), B(0x61)), -0xA0, 0xA0);
        W(0x3A) = Clamp_S16(Sat_Sub_S16_v2(B(0x14), SB(4)), -0xA0, 0xA0);
    }

    /* the delay's correction */
    if (W(0x40) != 0 && SB(4) <= (unsigned char)Sat_Sub_U8(SET_PT, ACT_PT)) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_cam_mdl_dif_ivvt), (unsigned char)ABS(SW(0x40)));
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_dly_ivvt_1_ivvt), B(0x6B));
        r = Get_IP_Byte_3D_Table(TAB(0x04));
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_3_ivvt), U8(n_32));
        r = (Get_IP_Byte_2D_Table(TAB(0x08)) * r) >> 6;
        if (SW(0x40) < 0) {
            W(0x42) = -r;
            W(0x44) = SW(0x46) < 0 ? Sat_Sub_S16(SW(0x46), r) : -r;
        } else {
            W(0x42) = r;
            W(0x44) = SW(0x46) > 0 ? Sat_Add_S16(SW(0x46), r) : r;
        }
    } else {
        W(0x42) = 0;
        W(0x44) = 0;
    }

    /* the adjustment */
    W(0x50) = Sat_Sub_S16(SW(0x3E), SW(0x44));
    aligned = (SW(0x50) < 0) == (B(0x65) != 0);
    if (B(0x66) != 0 || W(0x36) == 0 || aligned) {
        W(0x5A) = ABS(SW(0x50));
        W(0x56) = 0;
    } else {
        W(0x56) = Div_U32_U16_Round(L(0x30) - L(0x04), 0x75);
        W(0x5A) = Sat_Sub_U16(ABS(SW(0x50)), Sub_Floor0_S16(W(0x56), W(0x4A)));
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_1_ivvt), U8(n_32));
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_toil_1_ivvt), U8(toil));
    if (W(0x5A) == 0
        || (W(0x5A) < Get_IP_Byte_3D_Table(TAB(0x18)) && (W(0x36) == 0 || B(0x66) != 0 || aligned))) {
        W(0x36) = 0;
    } else {
        if (SW(0x50) < 0) {
            B(0x64) = B(0x65);
            B(0x65) = 0;
        } else {
            B(0x64) = B(0x65) == 0;
            B(0x65) = 1;
        }
        if (B(0x64) != 0) {
            W(0x4C) = SB(0x0E);
        } else {
            W(0x4C) = ABS(SW(0x4A));
            if (W(0x4C) > SB(0x0E))
                W(0x4C) = SB(0x0E);
        }
        if (B(0x65) != 0) {
            W(0x3C) = Sat_Add_S16(SW(0x50), W(0x4C));
            W(0x36) = 1;
        } else {
            W(0x3C) = Sat_Sub_S16(SW(0x50), W(0x4C));
            W(0x36) = 2;
        }
    }
    L(0x24) = L(0x04);

    /* the measurement */
    switch (W(0x34)) {
    case 0:
        if (W(0x36) == 0) {
            W(0x58) = U16(t_dly_mes_ivvt);
            W(0x34) = 1;
        } else {
            Read_T1_Extended(m + 0x2C);
            W(0x34) = 3;
        }
        break;
    case 1:
    case 2:
        if (W(0x36) != 0) {
            Read_T1_Extended(m + 0x2C);
            W(0x34) = 3;
        } else if (W(0x34) == 1) {
            d = U16(t_dly_mes_ivvt) - W(0x58);
            if (d >= (unsigned)(3U * B(0x6B) << 6) >> 7)
                W(0x34) = 2;
        }
        break;
    case 3:
        L(0x2C) = L(0x04);
        if (W(0x36) == 0) {
            W(0x58) = U16(t_dly_mes_ivvt);
            W(0x34) = 1;
        }
        break;
    default:
        W(0x34) = 0;
        break;
    }

    /* the pulse */
    if (W(0x36) == 0) {
        W(0x52) = 0;
        if (B(0xA1) != 0 && B(0xA3) != B(0xEE))
            B(0xA1) = 0;
        if ((unsigned)m == INTAKE)
            cc16_reset();
        goto out;
    }
    r = Sat_Sub_U16(ABS(SW(0x3C)), W(0x56));
    if (B(0x14) > (unsigned char)Sat_Sub_U8(SET_PT, ACT_PT) && B(0x5F) == SET_PT) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tmag_ivvt_2_ivvt), U8(tmag_ivvt));
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_vb_ivvtpwm), U8(vb));
        W(0x52) = Mul_U16_Sat16(Sat_Add_U16_FFFF(r, Get_IP_Byte_3D_Table(TAB(0x1C))), 0x75);
    } else {
        W(0x52) = Mul_U16_Sat16(r, 0x75);
    }
    if (W(0x52) > c_t_sum_if_min_ivvt) {
        B(0xA2) = 0;
        if (B(0xA1) != 0 && B(0xA3) != B(0xEE))
            B(0xA1) = 0;
    } else {
        B(0xA1) = 1;
        B(0xA2) = 1;
    }
    B(0x6C) = 0;
    if (W(0x36) == 1) {
        if (B(0xA2) == 0)
            SB(0x0F) = SB(0x12);
        else if ((unsigned)s == SLAVE_IN)
            SB(0x0F) = 0;
    } else {
        if (B(0xA2) == 0)
            SB(0x0F) = SB(0x13);
        else if ((unsigned)s == SLAVE_IN)
            SB(0x0F) = 0xFF;
    }
    if ((unsigned)m == INTAKE) {
        CC16_OFF();
        U8(ivvt_cc16_a) = 1;
        U8(hld_adj_ivvt_in_1) = 0;
        U16(ivvt_epwm_sum) = U16(ivvt_in_1_struct_ctl_ivvt_t_sum_if_ivvt);
        if (U16(ivvtepwm_frq) >= 2) {
            unsigned x = (unsigned)U8(ivvt_in_struct_ctl_cam_ivvt_ivvtepwm) << 8;

            U16(ivvt_epwm_div) = (unsigned)Div_S32_Signed(0x0002DC6CL, (long)U16(ivvtepwm_frq));
            U16(ivvt_epwm_duty) = x == 0xFF00 ? 0xFF00 : (unsigned)(((unsigned long)U16(ivvt_epwm_div) * x) >> 16);
        }
        U8(ivvt_cc16_b) = 1;
        CC16_ON();
    }
out:
    B(0x68) = (unsigned char)U16(state_ivvt_tran);
    B(0xA3) = B(0xEE);
}
