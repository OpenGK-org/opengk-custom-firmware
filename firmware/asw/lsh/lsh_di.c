/*
 * The downstream lambda sensor's heater, every other call (or every call
 * with conf_lam 2): its state (1 waiting for the catalyst's temperature,
 * 2 preheating by time, 3 ramping to the map's duty, 4 controlled on the
 * sensor's resistance, 5 the battery too high, others back to 2), the
 * resistance's deviation, and the duty by state (2 the preheat steps,
 * 3 towards the speed and air mass map by at most c_lsh_down_lgrd, 4 the
 * map times the integral factor plus c_lshpwm_down_as, the same ramp,
 * 5 the minimum); on the calls of the second half the duty to the PWM
 * register's value (lv_ivvt_f9c8).
 *
 * The integral factor (fac_lshpwm_down_ctl) saturating at its limits sets
 * lv_cam_ad_di_ivvt bit 11, which the next state-4 call consumes: held
 * there for c_t_lshpwm_down_lim_max calls, then back to 1.0 (8000H).
 *
 * The assembly jumped through the table at 47BEH (data_0xa0500.a66) into
 * arms that jumped into its shared tail, keeping the record (C74CH) in R9;
 * that kept it in assembly. Here the dispatch is a switch over near arms;
 * the table still holds their offsets (nothing jumps through it now), so
 * this stays at lsh_di.a66's place in the layout. Called from the task
 * table (far); nothing reads registers afterwards. Replaces lsh_di.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_lv_cam_ad_di_ivvt_6464(void) __asm__("SET_LV_CAM_AD_DI_IVVT_6464");
void _near Set_lv_cam_ad_di_ivvt_b64a(void) __asm__("SET_LV_CAM_AD_DI_IVVT_B64A");
void _near Set_lv_cam_ad_di_ivvt_b64b(void) __asm__("SET_LV_CAM_AD_DI_IVVT_B64B");
void _near Set_lv_cam_ad_di_ivvt_b64f(void) __asm__("SET_LV_CAM_AD_DI_IVVT_B64F");
void _near L_B64D4(void) __asm__("L_B64D4");
void _near L_B6500(void) __asm__("L_B6500");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define DI     lv_cam_ad_di_ivvt
#define STATE  lam_bank_1_lsh_down_struct_state_lsh_down
#define PWM    lam_bank_1_lsh_down_struct_lshpwm_down
#define T      lam_bank_1_lsh_down_struct_t_lsh_down_prev
#define TLIM   lam_bank_1_lsh_down_struct_t_lshpwm_down_lim
#define FAC    lam_bank_1_lsh_down_struct_fac_lshpwm_down_ctl
#define RDIF   lam_bank_1_lsh_down_struct_r_dif_down_ls
#define R_DOWN lam_bank_1_ls_cur_struct_r_down_ls

/* state 1: on once the catalyst is warm */
void _near Set_lv_cam_ad_di_ivvt_b64a(void)
{
    if (temp_cat_word > c_temp_cat_lsh_down)
        STATE = 2;
}

/* state 2: preheating, until the resistance is low or its time is up */
void _near L_B64D4(void)
{
    if (R_DOWN < c_r_down_min_prev || T == c_t_lsh_down_prev_max)
        STATE = 3;
}

/* state 5: the battery back below its limit restarts the preheating */
void _near Set_lv_cam_ad_di_ivvt_b64b(void)
{
    if (vb <= c_vb_lsh_max) {
        T = 0;
        STATE = 2;
    }
    L_B64D4();
}

/* any other state: back to 2, off */
void _near Set_lv_cam_ad_di_ivvt_b64f(void)
{
    STATE = 2;
    T = 0;
    PWM = 0;
}

/* the duty towards d by at most c_lsh_down_lgrd; 1 when it got there */
static _Bool ramp(unsigned char d)
{
    if ((unsigned char)subtract_r12_r13_negate_if_not_rets_r4(d, PWM) > c_lsh_down_lgrd) {
        if (PWM > d)
            PWM = (unsigned char)sub_r12_13_ret_r4(PWM, c_lsh_down_lgrd);
        else
            PWM = (unsigned char)Sat_Add_U8(PWM, c_lsh_down_lgrd);
        return 0;
    }
    PWM = d;
    return 1;
}

/* state 2: the preheat duty by its time */
static void preheat(void)
{
    if (T > c_t_lsh_down_prev_3)
        PWM = 0xFF;
    else if (T > c_t_lsh_down_prev_2)
        PWM = c_lshpwm_down_prev_3;
    else if (T > c_t_lsh_down_prev_1)
        PWM = c_lshpwm_down_prev_2;
    else
        PWM = c_lshpwm_down_prev_1;
    T++;
}

/* state 4: the map's duty times the integral factor on the resistance */
static void control(unsigned char d)
{
    unsigned f, k;
    _Bool sat;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_r_dif_down_ls_1_lshpwm_i), (unsigned)RDIF + 0x8000U);
    k = Get_IP_Word_2D_Table(CAL_AT(ip_lshpwm_i__r_dif_down_ls_1));
    f = Sat_Add_S16_v2(FAC, (int)(k + 0x8000U));
    if (f >= c_fac_lshpwm_down_i_max) {
        f = c_fac_lshpwm_down_i_max;
        _putbit(1, DI, 11);
    } else if (f <= c_fac_lshpwm_down_i_min) {
        f = c_fac_lshpwm_down_i_min;
        _putbit(1, DI, 11);
    }
    sat = TST(DI, 11);
    _putbit(0, DI, 11);
    if (sat) {
        if (TLIM >= c_t_lshpwm_down_lim_max)
            f = 0x8000;
        else
            TLIM++;
    } else {
        TLIM = 0;
    }
    FAC = f;
    d = (unsigned char)Add_Clamp_U8((Mul_Q15_Sat(FAC, (unsigned)d << 8) >> 8) & 0xFF,
                                    (unsigned)(int)c_lshpwm_down_as);
    ramp(d);
}

/* the resistance's deviation, the duty by state */
void _near L_B6500(void)
{
    unsigned char d;

    if (STATE == 3 || STATE == 4)
        RDIF = (int)Sat_Sub_S16_v2(c_r_down_sp_ls, R_DOWN);
    else if (STATE == 5)
        RDIF = 0;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_lshpwm_down), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_maf_lshpwm_down), ZS_U8(lv_iga_cc2b));
    d = Get_IP_Byte_3D_Table(CAL_AT(ip_lshpwm_down__n__maf));
    switch (STATE) {
    case 2:
        preheat();
        break;
    case 3:
        if (ramp(d)) {
            STATE = 4;
            FAC = 0x8000;
            TLIM = 0;
        }
        break;
    case 4:
        control(d);
        break;
    case 5:
        PWM = c_lshpwm_down_min;
        break;
    default:
        break;
    }
}

void Set_lv_cam_ad_di_ivvt_6464(void)
{
    if (TST(DI, 12) || conf_lam == 2) {
        if (vb > c_vb_lsh_max) {
            STATE = 5;
        } else {
            switch (STATE) {
            case 1: Set_lv_cam_ad_di_ivvt_b64a(); break;
            case 2: L_B64D4(); break;
            case 3: break;
            case 4: break;
            case 5: Set_lv_cam_ad_di_ivvt_b64b(); break;
            default: Set_lv_cam_ad_di_ivvt_b64f(); break;
            }
        }
        L_B6500();
        if (TST(DI, 12))
            ZS_U16(lv_ivvt_f9c8) = (unsigned)(((unsigned long)((unsigned)PWM << 8) * 0x493EU) >> 16);
    }
    _putbit(!TST(DI, 12), DI, 12);
}
