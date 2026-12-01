/*
 * Ignition inhibit, the knock transition retard, the set-point ignition
 * efficiency and the ignition set point. Replaces iga_mpl.a66.
 *
 * lv_iga_tra_knk bits: 1 transition done (blocks a new one), 2 the
 * transition retard counts down, 3 cleared with them, 5 the set-point
 * efficiency below the base threshold (hysteresis), 4 the torque
 * intervention by ignition acts. The flag bits are written with _putbit
 * (BSET/BCLR), as in the assembly: compiler issue 33. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_ign_mpl_crk_max_c7e(void) __asm__("RESET_IGN_MPL_CRK_MAX_C7E");
void Reset_mpl_iga_act_c8a(void) __asm__("RESET_MPL_IGA_ACT_C8A");
void Calc_Inh_IGC(void) __asm__("CALC_INH_IGC");
void Calc_IGA_Tra_Knk(void) __asm__("CALC_IGA_TRA_KNK");
void Lookup_Df389_Tia(void) __asm__("LOOKUP_DF389_TIA");
void Set_iga_sp_e36(void) __asm__("SET_IGA_SP_E36");
void Calc_EFF_IGA_SP(void) __asm__("CALC_EFF_IGA_SP");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define tk lv_iga_tra_knk
#define inh_dly ZS_U8(g_f38b)
#define knk_fac ZS_U8(lv_knk_f389)
#define knk_cyc ZS_U8(lv_knk_f38a)
#define IP_IGA_DIF_SP IP2D(0x49BA)  /* over eff_iga_sp */
#define IP_TQI_REF    IP3D(0x49C2)  /* over n_32, maf_tqi_ref */

void Reset_ign_mpl_crk_max_c7e(void)
{
    ign_mpl_crk_max = 3;
    ign_mpl_nr = 0xFF;
}

void Reset_mpl_iga_act_c8a(void)
{
    mpl_iga_act = 0;
    inh_igc = 0;
    _putbit(0, lv_cdn_diag_maf_dif_ch_int, 15);
    iga_tra_knk = 0;
    _putbit(0, tk, 2);
    _putbit(0, tk, 3);
    _putbit(0, tk, 1);
}

/* All four cylinders inhibited with a crank tooth error (can_fd58 bit 9)
   or eight calls after the bit went; none otherwise */
void Calc_Inh_IGC(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    if (TST(can_fd58, 9)) {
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
            Get_Byte_X_Axis(CAL_AT(sst_lm_tab_zw_inst_kr), ZS_U8(lv_iga_cc2b));
            r = (signed char)(by_conf(CAL_AT(id_iga_tra_knk_at__n__maf),
                                      CAL_AT(id_iga_tra_knk__n__maf)) - 0x80);
            r = (signed char)SignByBit7_fe0f((unsigned)(int)r, knk_fac);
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
void Lookup_Df389_Tia(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(sst_tal_tab_zw_inst_fak), tia);
    if (TST(lv_conf_mis, 10))
        knk_fac = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_tra_fac_at__tia));
    else
        knk_fac = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_tra_fac__tia));
}

void Set_iga_sp_e36(void)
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
    if (sub_r12_r13_rets_r4(eff_iga_bas_cor, thd) > eff_iga_sp)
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
    iga_sp = (unsigned char)sub_r12_13_ret_r4(iga_ref_cor, iga_dif_sp);
}
