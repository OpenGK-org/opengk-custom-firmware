/*
 * Torque reserve coordination and the transmission torque reserve.
 * Replaces tqi_tq.a66.
 *
 * lv_act_cle_slv_ivvt bits: 14 a reserve above the minimum (with
 * hysteresis), 13 the reserve is requested, 12 the catalyst-heating
 * reserve. The flag bits are written with _putbit (BSET/BCLR): compiler
 * issue 33. tqi_req_tra_slow is compared signed, as in the assembly.
 * Calc_TQ_Add_Coord returns tq_add_act: its caller reads RH4 afterwards
 * (tools/callers.py); Calc_TQ_Add_Tra's callers read nothing.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

int Calc_TQ_Add_Coord(void) __asm__("CALC_TQ_ADD_COORD");
void Calc_TQ_Add_Tra(void) __asm__("CALC_TQ_ADD_TRA");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define act lv_act_cle_slv_ivvt
#define slow ((int)tqi_req_tra_slow)
#define IP_MAF_ADD_MAX IP3D(0x4652)     /* over n_32, tqi_add_max */

static int max_s(int a, int b)
{
    return a > b ? a : b;
}

static int min_s(int a, int b)
{
    return a < b ? a : b;
}

/* The highest torque the reserve may reach (from the ignition efficiency
   at the minimum angle, within tqi_max), the requested reserve (the
   largest of the reserve requests, from c_tq_add_min with hysteresis), and
   the torque with the reserve actually allowed. */
int Calc_TQ_Add_Coord(void)
{
    int t, mn, hys;

    tqi_add_max_tol = max_s(MulDiv_Round_S16(eff_iga_bas_cor, slow, eff_iga_min), slow);
    t = Sat_Sub_S16(tqi_add_max_tol, tq_dif_add_is_tol);
    tqi_add_max = max_s(min_s(t, tqi_max), 0);
    eff_iga_min_add_max = Div_Frac_U16_Q16(tqi_req_tra_slow, (unsigned)tqi_add_max << 1);
    tq_add_max = Max0_S16(Sat_Sub_S16(tqi_add_max, slow));
    maf_add_max = Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_MAF_ADD_MAX, n_32,
                                                         (unsigned)tqi_add_max);
    maf_kgh_add_max = multipied_r12_r13_UGT_r14_rets_r4(maf_add_max, n_C93C << 2, 0xC000);

    /* the catalyst-heating reserve */
    if (lc_inh_tq_add_ch != 0)
        tq_add_req_ch = 0;
    else
        tq_add_req_ch = max_s(ZS_S16(lv_tq_f73c), tq_add_ch);
    _putbit(tq_add_req_ch > c_tq_add_min_ch || TST(act, 13), act, 12);
    tqi_add_act_tmp_3 = min_s(Sat_Add_S16(slow, tq_add_req_ch), tqi_add_max);
    t = max_s(MulDiv_Round_S16(eff_iga_bas_cor, slow, eff_iga_min_teg), slow);
    tqi_add_max_teg = min_s(t, tqi_max);

    /* the other reserves */
    t = max_s(tq_add_is_bol, tq_add_tra);
    t = max_s(t, ZS_S16(lv_tq_f742));
    t = max_s(t, tq_add_cp);
    t = max_s(t, tq_add_acc);
    t = max_s(t, tq_add_pste);
    t = max_s(t, tq_add_heat_acc);
    t = max_s(t, tq_add_trans);
    if (TST(lv_fcut_fast, 4)) {
        hys = c_tq_add_hys_cru;
        mn = c_tq_add_min_cru;
    } else {
        hys = c_tq_add_hys;
        mn = c_tq_add_min;
    }
    if (t > mn)
        _putbit(1, act, 14);
    if (t <= Sat_Sub_S16(mn, min_s(mn, hys)))
        _putbit(0, act, 14);
    if (lc_inh_tq_add == 0 && TST(act, 14)) {
        tq_add_req = Max0_S16(t);
        _putbit(1, act, 13);
    } else {
        tq_add_req = 0;
        _putbit(0, act, 13);
    }
    t = max_s(Sat_Add_S16(slow, tq_add_req), 0);
    t = min_s(t, tqi_add_max_teg);
    tqi_add_act_tmp_2 = min_s(t, tqi_add_max);
    tqi_add_act_tmp_1 = max_s(tqi_add_act_tmp_2, tqi_add_act_tmp_3);
    tq_add_req_max_teg = Max0_S16(Sat_Sub_S16(tqi_add_act_tmp_2, slow));
    tqi_add_act = TST(lv_ast, 6) ? tqi_add_act_tmp_1 : slow;
    tq_add_req_act = Max0_S16(Sat_Sub_S16(min_s(tqi_bas_max, tqi_add_act), slow));
    tq_add_act = Sat_Add_S16(tqi_add_act, tq_loss);
    return tq_add_act;
}

/* the transmission's reserve: the request difference scaled by the map
   over it (at most 7FFFh), at most the map over n_32; 0 without a
   positive difference */
void Calc_TQ_Add_Tra(void)
{
    unsigned t;

    Get_IP_Word_Y_Axis(CAL_AT(ldp_tq_req_dif_tra_fac_tq_tra), (unsigned)tq_req_dif_tra);
    fac_tq_tra = Get_IP_Word_2D_Table(CAL_AT(ip_fac_tq_tra__tq_req_dif_tra));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32_tq_add_tra), n_32);
    tq_add_tra_1 = (int)Get_IP_Word_2D_Table(CAL_AT(ip_tq_add_tra__n_32));
    if (tq_req_dif_tra > 0) {
        t = Mul_Shift_U16_Sat32((unsigned)tq_req_dif_tra, fac_tq_tra, 11);
        tq_add_tra_2 = (int)(t >= 0x7FFFU ? 0x7FFFU : t);
        tq_add_tra = min_s(tq_add_tra_2, tq_add_tra_1);
    } else {
        tq_add_tra_2 = 0;
        tq_add_tra = 0;
    }
}
