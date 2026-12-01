/*
 * Thermostat diagnosis: after a cold start (lv_err_pres_mwss bit 4: armed)
 * the warm-up is watched (times at part load, low and high speed, idle;
 * the coolant rise over 40h) until the coolant reaches the opening
 * temperature, then judged: bit 6 done, bit 5 passed, bit 7 failed or not
 * valid, bit 9 the coolant rose too slowly. Replaces th_thermostat.a66.
 * Diag_Thermostat is a pointer-table target; callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_Thermostat(void) __asm__("DIAG_THERMOSTAT");
void Calc_Thermostat_Diag_State(void) __asm__("CALC_THERMOSTAT_DIAG_STATE");
void Diag_Lam_Lim_d1cc(void) __asm__("DIAG_LAM_LIM_D1CC");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define m lv_err_pres_mwss
#define b4 lv_er_carb_b4

/* a time counter, saturating */
#define COUNT(t) do { if ((t) < 0xFFFF) (t)++; } while (0)

static void passed(int ok)
{
    if (ok)
        _putbit(1, m, 5);
    else
        _putbit(0, m, 5);
    _putbit(0, m, 7);
    _putbit(1, m, 6);
    tco_th_diag = tco_mes;
}

static void judge_vs_min(void)
{
    if (vs_min_perc_th_diag > c_vs_min_perc_max_th_diag)
        _putbit(1, m, 7);
    else
        passed(0);
}

void Diag_Thermostat(void)
{
    if (!TST(m, 8)) {
        if (tco_st > c_tco_st_min_th_diag && tco_st < c_tco_st_max_th_diag &&
            tia_st > c_tia_st_min_th_diag)
            _putbit(1, m, 4);
        else
            _putbit(1, m, 7);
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
    if (TST(m, 6) || TST(b4, 14) || TST(m, 7)) {
        _putbit(0, m, 4);
        ZS_U16(diag_f97e) = 0;
    }
    if (!TST(m, 4)) {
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
            sub_r12_r13_rets_r4((unsigned)tia_min_th_diag + 0x40, tia_st));
        if (tco_mes >= c_tco_wup_min_th_diag)
            judge_vs_min();
        else if (puc_perc_th_diag > c_puc_perc_max_th_diag ||
                 Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x47FC), tia_min_th_diag) < load_min_perc_th_diag ||
                 vs_max_perc_th_diag > c_vs_max_perc_max_th_diag ||
                 Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x47F4), tia_min_th_diag) < vs_min_perc_th_diag ||
                 tia_de_th_diag < c_tia_de_max_th_diag || tia_min_th_diag < c_tia_st_min_th_diag ||
                 TST(m, 9))
            _putbit(1, m, 7);
        else
            passed(1);
    } else {
        COUNT(t_act_th_diag);
        if (TST(lv_pl, 2))
            COUNT(t_puc_th_diag);
        if (maf_kgh <= c_load_min_th_diag)
            COUNT(t_load_min_th_diag);
        if (vs <= c_vs_min_th_diag)
            COUNT(t_vs_min_th_diag);
        if (vs > c_vs_max_th_diag)
            COUNT(t_vs_max_th_diag);
        if (tia < tia_min_th_diag)
            tia_min_th_diag = tia;
        if (n_C93C > c_n_max_th_diag && t_tco_de_th_diag == 0) {
            t_tco_de_th_diag = c_t_tco_de_th_diag;
            tco_de_ini_th_diag = tco_mes;
            tco_de_th_diag = (unsigned char)Sat_HiByte_ff(
                sub_r12_r13_rets_r4((unsigned)tco_mes + 0x40, tco_de_ini_th_diag));
        } else if (t_tco_de_th_diag != 0) {
            tco_de_th_diag = (unsigned char)Sat_HiByte_ff(
                sub_r12_r13_rets_r4((unsigned)tco_mes + 0x40, tco_de_ini_th_diag));
            t_tco_de_th_diag--;
        }
        if (tco_de_th_diag < c_tco_de_max_th_diag)
            _putbit(1, m, 9);
    }
    state_th_diag = TST(b4, 14) ? 2 : TST(m, 7) ? 3 : TST(m, 6) ? 1 : 0;
    Diag_Lam_Lim_d1cc();
}

void Calc_Thermostat_Diag_State(void)
{
    if (TST(obd_sf, 13))
        return;
    _putbit(0, m, 7);
    _putbit(0, b4, 14);
    _putbit(0, m, 6);
    _putbit(0, m, 8);
    state_th_diag = 0;
    _putbit(0, m, 9);
}
