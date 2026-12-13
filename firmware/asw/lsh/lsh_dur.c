/*
 * The upstream lambda sensor's heater: its state (1 warming, 2 the sensor
 * hot, 3 at its rise time, 4 controlled, 5 the battery too high, others
 * back to 2) and its effective voltage by state (1 rising to the lesser of
 * its maximum and the battery, 2 reduced, 3 falling, 4 from the speed and
 * exhaust map, 5 the protection value), then held at its limit for a while
 * once it has stayed above the tolerance (t_lsh_up_tol, t_lsh_up_lim), and
 * the PWM from it. Repeated conf_lam times on the same record (bank 1's).
 *
 * The assembly jumped through two tables (47C8H, 47D2H in
 * data_0xa0500.a66) into arms that jumped on to the second dispatch and
 * the shared tail, keeping the record in R9; that kept it in assembly.
 * Here both dispatches are switches over near arms; the tables still hold
 * their offsets (nothing jumps through them now), so this stays at
 * lsh_dur.a66's place in the layout, in the segment of lo_lsh_up_pwm.c
 * (Set_LSH_Up_PWM, called near). Called from the task table (far);
 * nothing reads registers afterwards. Replaces lsh_dur.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/lo/lo.h"
#include "bits.h"

void Calc_LSH_Up_Loop(void) __asm__("CALC_LSH_UP_LOOP");
void _near LSH_Up_St5_Vb_High(void) __asm__("LSH_UP_ST5_VB_HIGH");
void _near LSH_Up_St2_Hot(void) __asm__("LSH_UP_ST2_HOT");
void _near LSH_Up_St3_Rise(void) __asm__("LSH_UP_ST3_RISE");
void _near LSH_Up_V_Prot(void) __asm__("LSH_UP_V_PROT");
void _near LSH_Up_V_Rise(void) __asm__("LSH_UP_V_RISE");
void _near LSH_Up_V_Fall(void) __asm__("LSH_UP_V_FALL");
void _near LSH_Up_V_Ctl(void) __asm__("LSH_UP_V_CTL");
void _near LSH_Up_St1_Warming(void) __asm__("LSH_UP_ST1_WARMING");
void _near LSH_Up_Voltage(void) __asm__("LSH_UP_VOLTAGE");
void _near LSH_Up_V_Reduced(void) __asm__("LSH_UP_V_REDUCED");

#define STATE lsh_up_bank_1_state_lsh_up
#define T     lsh_up_bank_1_t_lsh_up
#define V     lsh_up_bank_1_v_efc_lsh_up
#define TOL   lsh_up_bank_1_t_lsh_up_tol
#define LIM   lsh_up_bank_1_t_lsh_up_lim

/* the controlled voltage from the speed and the exhaust temperature */
static unsigned char v_ctl(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_v_efc_lsh_ctl), n_32);
    Get_IP_Word_X_Axis(CAL_AT(ldp_teg_dyn_v_efc_lsh_ctl), teg_dyn);
    return Get_IP_Byte_3D_Table(CAL_AT(ip_v_efc_lsh_up_ctl__n__teg_dyn));
}

/* state 1: warming, until the rise time (3) or, past the temperature
   threshold, the sensor hot (2) */
void _near LSH_Up_St1_Warming(void)
{
    if (T > c_t_lsh_rise)
        STATE = 3;
    else if (T > c_t_lsh_temp_thd && !TST(lv_maf_puls, 13))
        STATE = 2;
}

/* state 5: the battery back below its limit starts warming again */
void _near LSH_Up_St5_Vb_High(void)
{
    if (vb <= c_vb_prot_max) {
        T = 0;
        V = ZS_U8(v_efc_lsh_up_ini);
        STATE = 1;
    }
    LSH_Up_St1_Warming();
}

/* state 2: the sensor cold again */
void _near LSH_Up_St2_Hot(void)
{
    if (TST(lv_maf_puls, 13)) {
        STATE = 1;
        T = 0;
    }
}

/* state 3: controlled once the voltage is below the map's */
void _near LSH_Up_St3_Rise(void)
{
    if (V < v_ctl())
        STATE = 4;
}

/* the voltage by state */
void _near LSH_Up_V_Rise(void)
{
    unsigned char lim;

    V = (unsigned char)Sat_Add_U8(V, c_inc_v_efc);
    lim = c_v_efc_lsh_up_max >= vb ? vb : c_v_efc_lsh_up_max;
    if (V > lim)
        V = lim;
}

void _near LSH_Up_V_Reduced(void)
{
    V = c_v_efc_red;
}

void _near LSH_Up_V_Fall(void)
{
    V = (unsigned char)Sat_Sub_U8(V, c_dec_v_efc);
}

void _near LSH_Up_V_Ctl(void)
{
    V = v_ctl();
    T = 0;
}

void _near LSH_Up_V_Prot(void)
{
    T = 0;
    V = c_v_efc_lsh_up_prot;
}

/* the voltage by state, then held at its limit for t_lsh_up_lim once it
   has stayed above the tolerance for t_lsh_up_tol */
void _near LSH_Up_Voltage(void)
{
    switch (STATE) {
    case 1: LSH_Up_V_Rise(); break;
    case 2: LSH_Up_V_Reduced(); break;
    case 3: LSH_Up_V_Fall(); break;
    case 4: LSH_Up_V_Ctl(); break;
    case 5: LSH_Up_V_Prot(); break;
    default: STATE = 2; break;
    }
    if (LIM != 0) {
        if (LIM < c_t_lsh_up_lim) {
            LIM++;
            if (V >= c_v_efc_lsh_up_lim)
                V = c_v_efc_lsh_up_lim;
        } else {
            LIM = 0;
        }
    } else if (V > c_v_efc_lsh_up_tol) {
        if (TOL < c_t_lsh_up_tol) {
            TOL++;
        } else {
            LIM++;
            TOL = 0;
            V = c_v_efc_lsh_up_lim;
        }
    } else {
        TOL = 0;
    }
}

void Calc_LSH_Up_Loop(void)
{
    unsigned char i;

    for (i = 0; i < conf_lam; i++) {
        if (T < 0xFF)
            T++;
        if (vb > c_vb_prot_max) {
            STATE = 5;
        } else {
            switch (STATE) {
            case 1: LSH_Up_St1_Warming(); break;
            case 2: LSH_Up_St2_Hot(); break;
            case 3: LSH_Up_St3_Rise(); break;
            case 4: break;
            case 5: LSH_Up_St5_Vb_High(); break;
            default: STATE = 2; break;
            }
        }
        LSH_Up_Voltage();
    }
    Set_LSH_Up_PWM();
}
