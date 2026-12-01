/*
 * IVVT cam set point: its base from the maps (idle, part load, full load,
 * faded by the temperature factors), the additive and after-start set
 * points, the start offset, the ramp after a state change, and the
 * limits. Replaces ivvt_clc.a66.
 *
 * All the set point bytes are in the IVVT structure at 0CBCEH; nothing is
 * computed while IVVT is inhibited (ivvt_in_1_struct_ivvt_lv_inh_ivvt).
 * state_ivvt, state_ivvt_tran and state_ivvt_act are read as words (the
 * header declares bytes); lv_ivvt_c20f keeps the low byte of the last
 * transition. lv_ct bit 14: the pedal above the full-load threshold. The
 * flag bit is written with _putbit (BSET/BCLR): compiler issue 33.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cam_Sp_Clc(void) __asm__("CALC_CAM_SP_CLC");
void Calc_IVVT_CamSp_Clc_2(void) __asm__("CALC_IVVT_CAMSP_CLC_2");
void Calc_Cam_Sp_Ctl(void) __asm__("CALC_CAM_SP_CTL");
void Calc_IVVT_CamSp_Fac(void) __asm__("CALC_IVVT_CAMSP_FAC");
void Set_Dcbd4_b06(void) __asm__("SET_DCBD4_B06");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)

#define inh       ivvt_in_1_struct_ivvt_lv_inh_ivvt
#define sp        ivvt_in_struct_sp_ivvt_cam_sp_ivvt
#define sp_clc    ivvt_in_struct_sp_ivvt_cam_sp_clc_ivvt
#define sp_afs    ivvt_in_struct_sp_ivvt_cam_sp_clc_afs_ivvt
#define sp_lgrd   ivvt_in_struct_sp_ivvt_cam_sp_clc_lgrd_ivvt
#define sp_dyw    ivvt_in_struct_sp_ivvt_cam_sp_dyw_ivvt
#define lv_dyw    ivvt_in_struct_sp_ivvt_lv_cam_sp_dyw_ivvt
#define lv_tog    ivvt_in_struct_sp_ivvt_lv_tog_cam_sp
#define fac_is    ivvt_in_struct_sp_ivvt_fac_cam_sp_is_ivvt
#define fac_pl    ivvt_in_struct_sp_ivvt_fac_cam_sp_pl_ivvt
#define add_on    ivvt_in_struct_sp_add_ivvt_lv_cam_sp_add_ivvt
#define st        ZS_U16(state_ivvt)
#define st_tran   ZS_U16(state_ivvt_tran)
#define st_act    ZS_U16(ivvt_in_1_struct_ctl_ivvt_state_ivvt_act)
#define last_tran ZS_U8(lv_ivvt_c20f)
#define lgrd_on   ZS_U8(lv_ivvt_cbd4)
#define lgrd_t    ZS_U16(lv_ivvt_f952)
#define maf_z1    ZS_U16(lv_ivvt_c57e)
#define maf_z2    ZS_U16(lv_ivvt_c580)

#define IP_PV_FL     IP2D(0x4530)       /* over n_C93C */
#define IP_SP_SRC    IP2D(0x4538)       /* at 0: the set point's source */
#define IP_SP_GRD    IP3D(0x4540)       /* over n_C93C, maf_ivvt_grd */

/* the set points that follow the current one, or the start value */
static void sp_set(unsigned char v)
{
    sp_afs = v;
    sp_clc = v;
    sp_lgrd = v;
}

/* v (a sum) limited to FFh */
static unsigned char lim_ff(unsigned v)
{
    return v > 0xFF ? 0xFF : (unsigned char)v;
}

void Calc_Cam_Sp_Clc(void)
{
    last_tran = 0;
    Calc_IVVT_CamSp_Fac();
    if (inh == 0) {
        sp_afs = c_cam_ini_in;
        sp_lgrd = c_cam_ini_in;
        sp = c_cam_ini_in;
        lv_tog = 0;
    }
}

void Calc_IVVT_CamSp_Clc_2(void)
{
    last_tran = 0;
    if (inh == 0) {
        lgrd_t = 0;
        lgrd_on = 0;
        sp_afs = c_cam_ini_in;
        sp_lgrd = c_cam_ini_in;
        sp = c_cam_ini_in;
    }
}

/* the base set point from the maps: the higher one faded toward the lower
   one by the factor (Ramp_S16_Q5) */
static void sp_base(void)
{
    unsigned a;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 14)) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_2_ivvt), n_C93C);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_ivvt_1_ivvt), maf_ivvt);
        if (inh == 0 && add_on != 0) {
            a = Get_IP_Byte_3D_Table(CAL_AT(ip_cam_sp_tco_2_is_ivvt_in));
            sp_afs = (unsigned char)Ramp_S16_Q5(Get_IP_Byte_3D_Table(CAL_AT(ip_cam_sp_tco_1_is_ivvt_in)),
                                                a, (unsigned)(int)fac_is);
        }
    } else if (TST(lv_ct, 14)) {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_1_ivvt), n_C93C);
        if (inh == 0 && add_on != 0) {
            a = Get_IP_Byte_2D_Table(CAL_AT(ip_cam_sp_tco_2_fl_ivvt_in));
            sp_afs = (unsigned char)Ramp_S16_Q5(Get_IP_Byte_2D_Table(CAL_AT(ip_cam_sp_tco_1_fl_ivvt_in)),
                                                a, (unsigned)(int)fac_pl);
        }
    } else {
        Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_1_ivvt), n_C93C);
        Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_ivvt_2_ivvt), maf_ivvt);
        if (inh == 0 && add_on != 0) {
            a = Get_IP_Byte_3D_Table(CAL_AT(ip_cam_sp_tco_2_pl_ivvt_in));
            sp_afs = (unsigned char)Ramp_S16_Q5(Get_IP_Byte_3D_Table(CAL_AT(ip_cam_sp_tco_1_pl_ivvt_in)),
                                                a, (unsigned)(int)fac_pl);
        }
    }
}

/* the reaction to a new transition of the state machine */
static void on_tran(void)
{
    if (st_tran == 3) {
        if (inh == 0) {
            sp_set(sp);
            sp_dyw = c_cam_ini_in;
        }
    } else if (st == 0 || st_tran == 8) {
        if (inh == 0) {
            lgrd_on = 0;
            lgrd_t = 0;
            sp = c_cam_ini_in;
        }
    } else if (st_tran == 0x0B) {
        if (inh == 0) {
            sp_set(sp);
            lgrd_t = c_t_cam_sp_lgrd_ivvt;
            lgrd_on = 1;
            sp_dyw = c_cam_ini_in;
        }
    } else if (st == 3) {
        if (inh == 0) {
            sp_afs = c_cam_ini_in;
            sp = c_cam_ini_in;
            sp_lgrd = c_cam_ini_in;
        }
    }
}

/* While IVVT runs (state 2, or 4 with lv_dc_rbm bit 15): the set point
   source (the map at 4538H: 0 the maps with the dynamic minimum and the
   additive set point, 1 the after-start one, else lv_ivvt_cbca; the trip
   set point under the trip bit) plus the start offset, ramped down after
   a transition to 0BH, limited, and to the start value inside its
   hysteresis. In state 2 the dynamic set point and the toggle follow. */
void Calc_Cam_Sp_Ctl(void)
{
    unsigned char r = 0, src;
    unsigned v;

    if ((unsigned char)st_tran != last_tran)
        on_tran();
    last_tran = (unsigned char)st_tran;
    if ((st == 4 && TST(lv_dc_rbm, 15)) || st == 2) {
        _putbit((unsigned char)Get_Byte_2D_Table_DWord_YWord(IP_PV_FL, n_C93C) < pv_av, lv_ct, 14);
        if (TST(lv_cam_ad_di_ivvt, 4)) {
            if (inh == 0)
                sp_clc = ivvt_in_struct_diag_mec_cam_ivvt_cam_sp_trip_ivvt;
        } else {
            src = (unsigned char)Get_Byte_2D_Table_DWord_YByte(IP_SP_SRC, 0);
            if (src == 0) {
                sp_base();
                maf_ivvt_grd = (int)Sat_Sub_S16_v2(maf_ivvt, lc_maf_ivvt_grd_conf != 0 ? maf_z1
                                                                                       : maf_z2);
                if (inh == 0) {
                    v = (unsigned char)Get_Byte_3D_Table_DWord_XWord_YWord(
                        IP_SP_GRD, n_C93C, (unsigned)maf_ivvt_grd + 0x8000U);
                    r = (unsigned char)Max_U16(sp_afs, (unsigned char)sub_r12_13_ret_r4(sp_clc, v));
                    if (add_on != 0)
                        r = lim_ff(Sat_Add_S16_v2(r, ivvt_in_struct_sp_add_ivvt_cam_sp_add_ivvt));
                    else
                        r = ivvt_in_struct_sp_add_ivvt_cam_sp_value_ivvt;
                }
            } else if (inh == 0) {
                r = src == 1 ? ivvt_in_struct_sp_afl_ivvt_cam_sp_clc_afl_ivvt : ZS_U8(lv_ivvt_cbca);
            }
            if (inh == 0) {
                r = lim_ff(Sat_Add_S16_v2(r, c_cam_sp_as_ivvt_in));
                if (lgrd_on != 0) {
                    sp_lgrd--;
                    if (r >= sp_lgrd) {
                        lgrd_t = 0;
                        lgrd_on = 0;
                    }
                    r = sp_lgrd;
                }
                sp_clc = r;
            }
        }
        if (inh == 0) {
            if (st_act == 3 ||
                (unsigned char)subtract_r12_r13_negate_if_not_rets_r4(sp, sp_clc) > c_cam_sp_dif_max_ivvt)
                r = (unsigned char)Clamp_U16_v2(
                    sp_clc, (unsigned char)sub_r12_13_ret_r4(c_cam_ini_in, c_cam_adj_rng_max_in),
                    c_cam_ini_in);
            else
                r = sp;
            if (r > (unsigned char)sub_r12_13_ret_r4(c_cam_ini_in, c_cam_sp_hys_neut_ivvt_in))
                sp = c_cam_ini_in;
            else
                sp = r;
        }
    }
    if (st == 2 && inh == 0) {
        if ((unsigned char)subtract_r12_r13_negate_if_not_rets_r4(sp_dyw, sp) > c_cam_sp_dif_adh_ivvt) {
            lv_dyw = 0;
            sp_dyw = sp;
        } else {
            lv_dyw = 1;
        }
        lv_tog = lv_tog == 0;
    }
    maf_z2 = maf_z1;
    maf_z1 = maf_ivvt;
}

/* the temperature factors of the fade (80h offset) */
void Calc_IVVT_CamSp_Fac(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_1_ivvt), tco);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco_st_1_ivvt), tco_st);
    if (inh == 0) {
        fac_is = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_fac_cam_sp_is_ivvt_in)) - 0x80);
        fac_pl = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_fac_cam_sp_pl_ivvt_in)) - 0x80);
    }
}

void Set_Dcbd4_b06(void)
{
    lgrd_on = 0;
}
