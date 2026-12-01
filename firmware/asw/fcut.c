/*
 * Engine speed limiter: the filtered speed gradient, the predicted speed
 * and the PI torque limit tqi_n_max. Replaces fcut.a66.
 *
 * lv_act_cle_slv_ivvt bits: 3 speed above the limit plus c_add_n_max_fcut
 * (hysteresis down to the limit), 2 the controller acts (the predicted
 * speed above the limit), 4 its I part restarts from the P part; 6, 7 and
 * 5 keep bits 3, 2 and 4 of the last call. The I part is a long whose
 * high word is g_c5ae and low word tq_n_max_dif_i. The flag bits are
 * written with _putbit (BSET/BCLR): compiler issue 33. Callers read no
 * registers afterwards, except R4 of Reset_pv_av_h_9d8 (its high byte;
 * tools/callers.py), which returns pv_av_h / 4 as the assembly left it.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_TQI_N_Max(void) __asm__("SET_TQI_N_MAX");
void Calc_N_PRED_MAX_LIM(void) __asm__("CALC_N_PRED_MAX_LIM");
unsigned Reset_pv_av_h_9d8(void) __asm__("RESET_PV_AV_H_9D8");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define act lv_act_cle_slv_ivvt
#define dif_i_hi ZS_S16(g_c5ae)
#define dif_i_lo ZS_U16(tq_n_max_dif_i)
#define dif_i    ZS_S32(tq_n_max_dif_i)
#define p_c5b6   ZS_S16(g_c5b6)
#define IP_N_GRD_THD IP2D(0x45C6)   /* over n_32 */
#define IP_PV_AV     IP2D(0x45CE)   /* over tps_av */

void Set_TQI_N_Max(void)
{
    tqi_n_max = c_tqi_max_pas;
}

/* a byte of the per-gear parameter (automatic or manual) at the gear's
   breakpoint */
static unsigned gear_byte(unsigned at_off, unsigned at_pag, unsigned mt_off, unsigned mt_pag)
{
    if (TST(abs_def, 4))
        return (unsigned char)Read_Byte_Far(at_off, at_pag);
    return (unsigned char)Read_Byte_Far(mt_off, mt_pag);
}

void Calc_N_PRED_MAX_LIM(void)
{
    int thd, ip;
    unsigned c;

    /* the gradient filter: a gradient above the speed's threshold passes,
       one below the threshold less the hysteresis is cut to 0 */
    thd = (signed char)(Get_IP_Byte_2D_Table_DWord_YByte(IP_N_GRD_THD, n_32) + 0x80);
    if (n_grd > thd) {
        n_grd_fil = n_grd;
    } else {
        thd -= c_n_grd_hys;
        if (n_grd < thd)
            n_grd_fil = 0;
    }
    c = TST(act, 2) ? c_crlc_n_grd_fil_2 : c_crlc_n_grd_fil_1;
    n_grd_fil_fil = (signed char)Sat_S8(Interp_S16(n_grd_fil_fil, n_grd_fil, c));

    /* the predicted speed */
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_gear), gear);
    if (n_grd_fil_fil > 0)
        n_pred_max_lim = Sat_Add_S16_v2(n_C93C, Mul_S16_Sat16(n_grd_fil_fil, gear_byte(
            CAL_AT(id_t_n_max_pred_at__gear), CAL_AT(id_t_n_max_pred_mt__gear))));
    else
        n_pred_max_lim = n_C93C;

    _putbit(TST(act, 3), act, 6);
    if (Add_r12_r13_Return_r4(n_max_thd, c_add_n_max_fcut) < n_C93C)
        _putbit(1, act, 3);
    else if (n_C93C <= n_max_thd)
        _putbit(0, act, 3);
    n_dif_max_lim = (int)Sat_Sub_S16_v2(n_max_thd, n_pred_max_lim);
    tq_n_max_dif_p = Mul_S16_Sat16(n_dif_max_lim, gear_byte(
        CAL_AT(id_fac_n_max_p_at__gear), CAL_AT(id_fac_n_max_p_mt__gear)));
    _putbit(TST(act, 2), act, 7);
    if (n_dif_max_lim < 0)
        _putbit(1, act, 2);
    else if (tqi_n_max >= (int)tqi_req_tra)
        _putbit(0, act, 2);
    _putbit(TST(act, 4), act, 5);
    _putbit((!TST(act, 3) && TST(act, 6)) || (TST(act, 2) && !TST(act, 7)), act, 4);
    if (!TST(act, 3) && TST(act, 6))
        p_c5b6 = Sat_Sub_S16((int)(0U - (unsigned)tqi_n_max_ref), tq_n_max_dif_p);
    else
        p_c5b6 = 0;

    /* the I part */
    if (TST(act, 2)) {
        ip = Mul_S16_Sat16(n_dif_max_lim, TST(abs_def, 4)
                                              ? Read_Word_Far(CAL_AT(id_fac_n_max_i_at__gear))
                                              : Read_Word_Far(CAL_AT(id_fac_n_max_i_mt__gear)));
        tq_n_max_inp_i = ip;
        if (tqi_n_max_1 < 0 && ip <= 0)
            tq_n_max_inp_i = 0;
        if (TST(act, 4) && !TST(act, 5)) {
            dif_i_hi = p_c5b6;
            dif_i_lo = 0;
        } else {
            dif_i = Sat_Add_S32(dif_i, (long)((unsigned long)(long)tq_n_max_inp_i << 8));
        }
    } else {
        tqi_n_max_ref = tqi_av;
        tq_n_max_dif_p = 0;
        dif_i_lo = 0;
        dif_i_hi = 0;
    }
    tq_n_max_dif = Sat_Add_S16(dif_i_hi, tq_n_max_dif_p);
    tqi_n_max_1 = Sat_Add_S16(tqi_n_max_ref, tq_n_max_dif);
    if (TST(act, 3))
        tqi_n_max_2 = 0;
    else if (TST(act, 2))
        tqi_n_max_2 = tqi_n_max_1 < 0 ? 0 : tqi_n_max_1;
    else
        tqi_n_max_2 = c_tqi_max_pas;

    /* the limit rises by c_tqi_n_max_inc a call toward a higher target
       (while the request is below it); it falls at once */
    if ((int)tqi_req_tra < tqi_n_max_2 &&
        (int)((unsigned)tqi_n_max_2 - (unsigned)c_tqi_n_max_inc) > tqi_n_max)
        tqi_n_max = (int)((unsigned)tqi_n_max + (unsigned)c_tqi_n_max_inc);
    else
        tqi_n_max = tqi_n_max_2;
}

unsigned Reset_pv_av_h_9d8(void)
{
    unsigned v = Get_IP_Word_2D_Table_DWord_YWord(IP_PV_AV, tps_av);

    pv_av_h = v;
    pv_av = (unsigned char)(v >> 2);
    return v >> 2;
}
