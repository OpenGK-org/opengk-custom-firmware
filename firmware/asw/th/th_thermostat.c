/*
 * Thermostat diagnosis: after a cold start (lv_th_diag_act: armed) the
 * warm-up is watched (times at part load, low and high speed, idle; the
 * coolant rise over 40h) until the coolant or its model reaches the
 * opening temperature, then judged: lv_th_diag_end done, lv_err_th_det
 * the fault (the model got there first), lv_th_diag_inh not valid (the
 * drive outside the conditions), lv_tco_de_max_th_diag the coolant rose
 * too slowly for a valid result. Replaces th_thermostat.a66.
 * Diag_Thermostat is a pointer-table target; callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "asw/th/th.h"
#include "bits.h"

void Diag_Thermostat(void) __asm__("DIAG_THERMOSTAT");

#define m flags_fd18
#define b4 lv_er_carb_b4

/* a time counter, saturating */
#define COUNT(t) do { if ((t) < 0xFFFF) (t)++; } while (0)

/* the result: a fault (lv_err_th_det) when the measured coolant stayed
   below the opening temperature after the model had passed it */
static void judged(int fault)
{
    if (fault)
        PUTFLAG(1, lv_err_th_det);
    else
        PUTFLAG(0, lv_err_th_det);
    PUTFLAG(0, lv_th_diag_inh);
    PUTFLAG(1, lv_th_diag_end);
    tco_th_diag = tco_mes;
}

static void judge_vs_min(void)
{
    if (vs_min_perc_th_diag > c_vs_min_perc_max_th_diag)
        PUTFLAG(1, lv_th_diag_inh);
    else
        judged(0);
}

void Diag_Thermostat(void)
{
    if (!TST(m, 8)) {
        if (tco_st > c_tco_st_min_th_diag && tco_st < c_tco_st_max_th_diag &&
            tia_st > c_tia_st_min_th_diag)
            PUTFLAG(1, lv_th_diag_act);
        else
            PUTFLAG(1, lv_th_diag_inh);
        _putbit(1, m, 8);
        t_act_th_diag = 0;
        t_puc_th_diag = 0;
        t_load_min_th_diag = 0;
        tia_min_th_diag = tia_st;
        t_vs_max_th_diag = 0;
        t_vs_min_th_diag = 0;
        t_tco_de_th_diag = 0;
        tco_de_th_diag = 0x40;
        tco_de_ini_th_diag = 0x40;
    }
    if (FLAG(lv_th_diag_end) || TST(b4, 14) || FLAG(lv_th_diag_inh)) {
        PUTFLAG(0, lv_th_diag_act);
        ZS_U16(tmr_thermostat) = 0;
    }
    if (!FLAG(lv_th_diag_act)) {
        /* nothing to watch */
    } else if (tco_mes > c_tco_th_open) {
        vs_min_perc_th_diag = (unsigned char)Div_Ratio_U8_Sat(t_vs_min_th_diag, t_act_th_diag);
        judge_vs_min();
    } else if (tco_sub_byte_1_ > c_tco_th_open) {
        puc_perc_th_diag = (unsigned char)Div_Ratio_U8_Sat(t_puc_th_diag, t_act_th_diag);
        load_min_perc_th_diag = (unsigned char)Div_Ratio_U8_Sat(t_load_min_th_diag, t_act_th_diag);
        vs_min_perc_th_diag = (unsigned char)Div_Ratio_U8_Sat(t_vs_min_th_diag, t_act_th_diag);
        vs_max_perc_th_diag = (unsigned char)Div_Ratio_U8_Sat(t_vs_max_th_diag, t_act_th_diag);
        tia_de_th_diag = (unsigned char)Sat_HiByte_ff(
            Sat_Sub_U16((unsigned)tia_min_th_diag + 0x40, tia_st));
        if (tco_mes >= c_tco_wup_min_th_diag)
            judge_vs_min();
        else if (puc_perc_th_diag > c_puc_perc_max_th_diag ||
                 Get_IP_Byte_2D_Table_DWord_YByte(IP2D(ip2d_load_min_perc_max_th_diag__near), tia_min_th_diag) < load_min_perc_th_diag ||
                 vs_max_perc_th_diag > c_vs_max_perc_max_th_diag ||
                 Get_IP_Byte_2D_Table_DWord_YByte(IP2D(ip2d_vs_min_perc_max_th_diag__near), tia_min_th_diag) < vs_min_perc_th_diag ||
                 tia_de_th_diag < c_tia_de_max_th_diag || tia_min_th_diag < c_tia_st_min_th_diag ||
                 FLAG(lv_tco_de_max_th_diag))
            PUTFLAG(1, lv_th_diag_inh);
        else
            judged(1);
    } else {
        COUNT(t_act_th_diag);
        if (FLAG(lv_puc))
            COUNT(t_puc_th_diag);
        if (maf_kgh <= c_load_min_th_diag)
            COUNT(t_load_min_th_diag);
        if (vs <= c_vs_min_th_diag)
            COUNT(t_vs_min_th_diag);
        if (vs > c_vs_max_th_diag)
            COUNT(t_vs_max_th_diag);
        if (tia < tia_min_th_diag)
            tia_min_th_diag = tia;
        if (n_eng > c_n_max_th_diag && t_tco_de_th_diag == 0) {
            t_tco_de_th_diag = c_t_tco_de_th_diag;
            tco_de_ini_th_diag = tco_mes;
            tco_de_th_diag = (unsigned char)Sat_HiByte_ff(
                Sat_Sub_U16((unsigned)tco_mes + 0x40, tco_de_ini_th_diag));
        } else if (t_tco_de_th_diag != 0) {
            tco_de_th_diag = (unsigned char)Sat_HiByte_ff(
                Sat_Sub_U16((unsigned)tco_mes + 0x40, tco_de_ini_th_diag));
            t_tco_de_th_diag--;
        }
        if (tco_de_th_diag < c_tco_de_max_th_diag)
            PUTFLAG(1, lv_tco_de_max_th_diag);
    }
    state_th_diag = TST(b4, 14) ? 2 : FLAG(lv_th_diag_inh) ? 3 : FLAG(lv_th_diag_end) ? 1 : 0;
    Diag_DTC_P0128();
}

void Calc_Thermostat_Diag_State(void)
{
    if (FLAG(lv_dc))
        return;
    PUTFLAG(0, lv_th_diag_inh);
    _putbit(0, b4, 14);
    PUTFLAG(0, lv_th_diag_end);
    _putbit(0, m, 8);
    state_th_diag = 0;
    PUTFLAG(0, lv_tco_de_max_th_diag);
}
