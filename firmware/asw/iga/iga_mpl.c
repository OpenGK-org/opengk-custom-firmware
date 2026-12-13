/*
 * Ignition inhibit, the knock transition retard, the set-point ignition
 * efficiency and the ignition set point. Replaces iga_mpl.a66.
 *
 * lv_iga_tra_knk bits: 1 transition done (blocks a new one), 2 the
 * transition retard counts down, 3 cleared with them, 5 the set-point
 * efficiency below the base threshold (hysteresis), 4 the torque
 * intervention by ignition acts. The flag bits are written with _putbit
 * (BSET/BCLR), as in the assembly. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/iga/iga.h"
#include "bits.h"

#define tk lv_iga_tra_knk
#define inh_dly ZS_U8(ctr_inh_igc_dly)
#define knk_fac ZS_U8(iga_tra_fac)
#define knk_cyc ZS_U8(ctr_iga_cycnr_tra_knk)
#define IP_IGA_DIF_SP IP2D(ip2d_iga_dif_sp__near)  /* over eff_iga_sp */
#define IP_TQI_REF    IP3D(ip3d_tqi_ref_4__near)  /* over n_32, maf_tqi_ref */

void Reset_ign_mpl_crk_max(void)
{
    ign_mpl_crk_max = 3;
    ign_mpl_nr = 0xFF;
}

void Reset_mpl_iga_act(void)
{
    mpl_iga_act = 0;
    inh_igc = 0;
    _putbit(0, lv_cdn_diag_maf_dif_ch_int, 15);
    iga_tra_knk = 0;
    _putbit(0, tk, 2);
    _putbit(0, tk, 3);
    _putbit(0, tk, 1);
}

/* With the ignition on (lv_ecu_stat bit 9): all four cylinders inhibited on
   a crank tooth error (lv_crk_tooth_err bit 9), none otherwise; with it off,
   all of them eight calls later */
void Calc_Inh_IGC(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    if (TST(lv_ecu_stat, 9)) {
        if (TST(lv_crk_tooth_err, 9)) {
            inh_igc |= 0x0F;
        } else {
            inh_dly = 0;
            inh_igc = 0;
        }
    } else if (inh_dly < 8) {
        inh_dly++;
    } else {
        inh_igc |= 0x0F;
    }
}

/* a byte of the n/load table (automatic with lv_conf_mis bit 10) at the
   breakpoints found last */
static unsigned char by_conf(unsigned at_off, unsigned at_pag, unsigned off, unsigned pag)
{
    if (TST(lv_conf_mis, 10))
        return (unsigned char)Read_Byte_Far_Scaled(at_off, at_pag);
    return (unsigned char)Read_Byte_Far_Scaled(off, pag);
}

/* On a tip-in (lv_err_tps_det bit 8, during lv_pl bit 0) a retard from
   the n/load map, scaled by the intake-temperature factor, replaces
   iga_tra_knk when it is lower (not below the rpl map at the warm-up
   condition) and holds for a number of cycles from the speed map. */
void Calc_IGA_Tra_Knk(void)
{
    signed char r, m;

    if (TST(lv_pl, 0)) {
        if (TST(tk, 1) && !TST(lv_err_tps_det, 9)) {
            _putbit(0, tk, 1);
            _putbit(0, tk, 3);
        }
        if (TST(lv_err_tps_det, 8) && !TST(tk, 1)) {
            Get_Byte_Y_Axis(CAL_AT(sstm_n_4_4), n_32);
            Get_Byte_X_Axis(CAL_AT(sst_lm_tab_zw_inst_kr), ZS_U8(maf_word_byte_1_));
            r = (signed char)(by_conf(CAL_AT(id_iga_tra_knk_at__n__maf),
                                      CAL_AT(id_iga_tra_knk__n__maf)) - 0x80);
            r = (signed char)Mul_Q8_S8((unsigned)(int)r, knk_fac);
            Get_Byte_Y_Axis(CAL_AT(sst_n_tab_zw_wetl), n_32);
            Get_Byte_X_Axis(CAL_AT(sstm_tkw_1_4), tco);
            m = 0;
            if (TST(eng_state_marker, 13) && TST(lv_err_tps_det, 9))
                m = (signed char)(Read_Byte_Far_Scaled(CAL_AT(id_iga_rpl__n__tco)) - 0x80);
            if (!(TST(eng_state_marker, 13) && TST(lv_err_tps_det, 9) && r > m)) {
                _putbit(1, tk, 2);
                if (r < iga_tra_knk) {
                    iga_tra_knk = r;
                    Get_Byte_Y_Axis(CAL_AT(sstm_n_4_4), n_32);
                    if (TST(lv_conf_mis, 10))
                        knk_cyc = (unsigned char)Read_Byte_Far(CAL_AT(id_iga_cycnr_tra_knk_at__n));
                    else
                        knk_cyc = (unsigned char)Read_Byte_Far(CAL_AT(id_iga_cycnr_tra_knk__n));
                    _putbit(0, tk, 1);
                    _putbit(0, tk, 3);
                }
            }
        }
    }
    if (TST(tk, 2)) {
        if (knk_cyc == 0) {
            iga_tra_knk = 0;
            _putbit(0, tk, 2);
            _putbit(0, tk, 3);
            _putbit(1, tk, 1);
        } else {
            knk_cyc--;
        }
    }
}

/* the intake-temperature factor of the transition retard */
void Lookup_IGA_Tra_Fac(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(sst_tal_tab_zw_inst_fak), tia);
    if (TST(lv_conf_mis, 10))
        knk_fac = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_tra_fac_at__tia));
    else
        knk_fac = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_tra_fac__tia));
}

void Set_iga_sp(void)
{
    iga_sp = 0xFF;
}

/* The ignition efficiency the torque set point needs (at most 8000h);
   below the base efficiency less a threshold (anti-jerk / idle ones)
   bit 5 is set, at or above the base it clears. With the ASR request
   (lv_asr_act bit 6) and bit 5 the ignition set point follows from it;
   FFh (none) otherwise. */
void Calc_EFF_IGA_SP(void)
{
    unsigned e, thd;
    int act;

    if (!TST(lv_ast, 6))
        return;
    e = Mul_Q15_Sat(eff_scc_av, Mul_Q15_Sat(eff_lamb_av, eff_egr_hom));
    e = Mul_Q15_Sat(Get_IP_Word_3D_Table_DWord_XWord_YByte(IP_TQI_REF, n_32, maf_tqi_ref), e);
    eff_iga_sp_1 = Div_Frac_U16_Q16((unsigned)tqi_sp >> 1, e);
    eff_iga_sp = eff_iga_sp_1 >= 0x8000U ? 0x8000U : eff_iga_sp_1;
    thd = TST(lv_act_aj, 1) ? c_eff_iga_thd_aj : c_eff_iga_thd_1;
    if (TST(lv_dc_rbm, 10)) {
        if (thd > c_eff_iga_thd_is)
            thd = c_eff_iga_thd_is;
    } else if (thd > c_eff_iga_thd_1) {
        thd = c_eff_iga_thd_1;
    }
    if (Sat_Sub_U16(eff_iga_bas_cor, thd) > eff_iga_sp)
        _putbit(1, tk, 5);
    else if (eff_iga_sp >= eff_iga_bas_cor)
        _putbit(0, tk, 5);
    act = lc_tq_iga_inh == 0 && TST(lv_asr_act, 6) && TST(tk, 5);
    _putbit(act, tk, 4);
    if (!act) {
        iga_sp = 0xFF;
        return;
    }
    iga_dif_sp = Get_IP_Byte_2D_Table_DWord_YWord(IP_IGA_DIF_SP, eff_iga_sp);
    iga_sp = (unsigned char)Sat_Sub_U8(iga_ref_cor, iga_dif_sp);
}
