/*
 * The manifold tuning valve (MTV): its variant flag (lv_conf_mtv bit 3,
 * c_conf_mtv), the requested position (g_c24a: c_mtv_req 1 the whole
 * travel, else 0; lv_inh_fsd_cp bit 0), and its state machine
 * (Calc_Fac_MTV, a task of the table at 0A22A4H): 0 the initialisation
 * (the motor driven to its end stop on P8.4, released when the position
 * switch P3.1 settles: the position from P3.1 and P6.5 in mtv_pos_sr),
 * 1 waiting for a new request, 2 and 3 driving towards it (P8.2 the
 * direction), each with its hold and operate timers g_c938/g_c93a; the
 * travel counted in mtv_ctr, fac_mtv its fraction of c_mtv_ctr_max, the
 * restarts in g_c249.
 *
 * The motor's image bits in imob_fda0 (4: on, 2: the direction) are
 * written with the port bits, as the assembly did. All far; callers read
 * RL6 (saved) or nothing (tools/callers.py). Replaces sys_mtv.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_MTV_Ctr(void) __asm__("CALC_MTV_CTR");
void Calc_Fac_MTV(void) __asm__("CALC_FAC_MTV");
void Set_Conf_MTV(void) __asm__("SET_CONF_MTV");
void Set_lv_inh_fsd_cp(void) __asm__("SET_LV_INH_FSD_CP");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8 ZS_U8
#define U16 ZS_U16
#define P3 ZS_SFR16(P3_FFC4)
#define P6 ZS_SFR16(P6_FFCC)
#define P8 (*(volatile unsigned *)0xFFD4U)
#define SWITCH TST(P3, 1)                               /* the position switch */
#define HOLD U16(g_c938)
#define OPERATE U16(g_c93a)
#define ST U8(st_mtv)
#define THD U8(thd_mtv)
#define REQ U8(g_c24a)
#define MAX c_mtv_ctr_max

/* the motor: on (bit 4) and its direction (bit 2), image and port */
#define MOTOR(on, dir)                                  \
    do {                                                \
        _putbit(dir, imob_fda0, 2);                     \
        _putbit(dir, P8, 2);                            \
        _putbit(on, imob_fda0, 4);                      \
        _putbit(on, P8, 4);                             \
    } while (0)

/* off: on first, then the direction, as the assembly cleared them */
#define MOTOR_OFF()                                     \
    do {                                                \
        _putbit(0, imob_fda0, 4);                       \
        _putbit(0, P8, 4);                              \
        _putbit(0, imob_fda0, 2);                       \
        _putbit(0, P8, 2);                              \
    } while (0)

void Calc_MTV_Ctr(void)
{
    if (!TST(lv_conf_mtv, 3))
        return;
    ST = 0;
    OPERATE = c_t_mtv_operate_max;
    HOLD = c_t_mtv_hld;
    U8(mtv_ctr) = 0;
    _putbit(SWITCH, lv_cam_ad_di_ivvt, 13);
    _putbit(TST(P6, 5), lv_cam_ad_di_ivvt, 14);
    MOTOR_OFF();
    Set_lv_inh_fsd_cp();
}

void Calc_Fac_MTV(void)
{
    unsigned char c = U8(mtv_ctr), a;

    if (!TST(lv_conf_mtv, 3))
        return;
    if (c > MAX) {
        U8(g_c249)++;
        Calc_MTV_Ctr();
    } else {
        U16(fac_mtv) = Div_Frac_U16_Q16(c, MAX);
    }
    switch (ST) {
    case 0:                                             /* the initialisation */
        if (TST(P8, 4)) {
            if (TST(lv_cam_ad_di_ivvt, 13) != SWITCH) {
                MOTOR_OFF();
                HOLD = c_t_mtv_ini_hld;
                return;
            }
            if (U8(vb) <= c_vb_min_mtv)
                return;
            if (OPERATE != 0) {
                OPERATE--;
                return;
            }
            MOTOR_OFF();
            _putbit(0, state_mtv, 1);
            _putbit(SWITCH, can_fd58, 15);
            _putbit(TST(P6, 5), state_mtv, 0);
            THD = MAX;
            U8(mtv_ctr) = MAX;
            U16(fac_mtv) = 0xFFFF;
            U16(mtv_pos_sr) = SWITCH ? 0xFF : 0;
            if (TST(P6, 5))
                U16(mtv_pos_sr) += 0xFF00;
            ST = 1;
            HOLD = c_t_mtv_hld;
        } else if (HOLD != 0) {
            HOLD--;
        } else {
            _putbit(SWITCH, lv_cam_ad_di_ivvt, 13);
            MOTOR(1, 0);
            OPERATE = c_t_mtv_ini - 1;
        }
        return;
    case 1:                                             /* waiting */
        if (HOLD != 0) {
            HOLD--;
            return;
        }
        a = REQ;
        if (c == a)
            return;
        if (c < a) {
            if (a >= MAX && (int)c < (int)MAX - 1) {
                THD = MAX - 1;
                HOLD = c_t_mtv_hld_end;
            } else {
                THD = a;
                HOLD = c_t_mtv_hld;
            }
            MOTOR(1, 0);
            ST = 3;
        } else {
            if (a == 0 && c > 1) {
                THD = 1;
                HOLD = c_t_mtv_hld_end;
            } else {
                THD = a;
                HOLD = c_t_mtv_hld;
            }
            MOTOR(1, 1);
            ST = 2;
        }
        OPERATE = c_t_mtv_operate_max;
        return;
    case 2:                                             /* driving down */
        if (OPERATE == 0) {
            Calc_MTV_Ctr();
            U8(g_c249)++;
            return;
        }
        if (U8(vb) > c_vb_min_mtv)
            OPERATE--;
        if (TST(state_mtv, 1))
            return;
        a = REQ;
        if (a == THD)
            return;
        if (a > THD) {
            _putbit(1, state_mtv, 1);
            HOLD = c_t_mtv_hld;
        } else if (a != 0) {
            _putbit(0, state_mtv, 1);
            THD = a;
            MOTOR(1, 1);
            ST = 2;
            HOLD = c_t_mtv_hld;
        } else {
            THD = 1;
            HOLD = c_t_mtv_hld_end;
        }
        return;
    case 3:                                             /* driving up */
        if (OPERATE == 0) {
            Calc_MTV_Ctr();
            U8(g_c249)++;
            return;
        }
        if (U8(vb) > c_vb_min_mtv)
            OPERATE--;
        if (TST(state_mtv, 1))
            return;
        a = REQ;
        if (a == THD)
            return;
        if (a < THD) {
            _putbit(1, state_mtv, 1);
            HOLD = c_t_mtv_hld;
        } else if (a < MAX) {
            _putbit(0, state_mtv, 1);
            THD = a;
            MOTOR(1, 0);
            ST = 3;
            HOLD = c_t_mtv_hld;
        } else {
            THD = MAX - 1;
            HOLD = c_t_mtv_hld_end;
        }
        return;
    default:
        Calc_MTV_Ctr();
        return;
    }
}

void Set_Conf_MTV(void)
{
    if (c_conf_mtv != 0)
        _putbit(1, lv_conf_mtv, 3);
}

void Set_lv_inh_fsd_cp(void)
{
    if (!TST(lv_conf_mtv, 3))
        return;
    if (c_mtv_req == 1) {
        _putbit(1, lv_inh_fsd_cp, 0);
        REQ = MAX;
    } else {
        _putbit(0, lv_inh_fsd_cp, 0);
        REQ = 0;
    }
}
