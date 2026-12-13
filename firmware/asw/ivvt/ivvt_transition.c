/*
 * IVVT state machine and inhibit; the idle speed adaptation conditions.
 * Replaces ivvt_transition.a66.
 *
 * state_ivvt: 0 off, 1 active, 2 reduced (oil too cold for the speed),
 * 3 fault, 4 adaptation; state_ivvt_tran gives the transition taken
 * (1-0EH). Both are words (the header declares bytes). lv_ct bit 13:
 * IVVT released (Set_IVVT_Released, a pointer target, sets it). The flag bits are
 * written with _putbit (BSET/BCLR), as in the assembly. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/ivvt/ivvt.h"
#include "bits.h"

void Set_IVVT_Released(void) __asm__("SET_IVVT_RELEASED");

#define st      ZS_U16(state_ivvt)
#define st_tran ZS_U16(state_ivvt_tran)
#define is_dly  ZS_U8(ctr_dly_is_ad)
#define ivvt_dly ZS_U8(ctr_cyc_cam_diag_ivvt)
#define IP_TOIL_RED  IP2D(ip2d_toil_max_ivvt__near)   /* over n_32 */
#define IP_F980      IP2D(ip2d_dly_st_ivvt__near)   /* over toil */

/* lv_ct bit 12: n near its set point for c_dly_is_ad calls; bit 11: the
   coolant in the adaptation window; bit 10: both, with the other
   conditions */
void IdleSpeedAdapt_Cond(void)
{
    unsigned d = n_dif < 0 ? 0U - (unsigned)n_dif : (unsigned)n_dif;

    if (d < c_n_delta) {
        if (is_dly < c_dly_is_ad)
            is_dly++;
        else
            _putbit(1, lv_ct, 12);
    } else {
        _putbit(0, lv_ct, 12);
        is_dly = 0;
    }
    _putbit(tco >= c_tco_ad_min_is && tco <= c_tco_ad_max_is, lv_ct, 11);
    _putbit(TST(lv_dc_rbm, 10) && TST(lv_ct, 11) && !TST(lv_cp_set_close, 0) &&
            !TST(lv_err_tps_det, 15) && TST(lv_ct, 12) && !TST(lv_cp_set_close, 1),
            lv_ct, 10);
}

void IVVT_Set_Inhibit(void)
{
    st = 0;
    st_tran = 0;
    ivvt_in_1_struct_ivvt_lv_inh_ivvt = c_cam_inh_ivvt == 1;
}

void Start_Tmr_IVVT_Toil(void)
{
    ZS_U16(tmr_ivvt_toil) = (unsigned char)Get_Byte_2D_Table_DWord_YByte(IP_F980, toil);
    _putbit(0, lv_ct, 13);
    ivvt_dly = c_sum_cyc_cam_diag_ivvt;
}

void Reset_state_ivvt(void)
{
    st = 0;
    st_tran = 0;
    ZS_U16(tmr_ivvt_toil) = 0;
    _putbit(0, lv_ct, 13);
}

static void to(unsigned s, unsigned t)
{
    st = s;
    st_tran = t;
}

/* the oil below its minimum less the hysteresis */
static int oil_cold(void)
{
    return (unsigned char)Sat_Sub_U8(c_toil_min_ivvt, c_toil_hys_ivvt) > toil;
}

static int vb_out(void)
{
    return vb < c_vb_min_ivvt || vb > c_vb_max_ivvt;
}

/* A trip fault (lv_diag_trip_avl_ivvt bit 1) leads to 3 from every state;
   cold oil or the battery voltage out of range back to 0. From 0 the
   release starts IVVT after the delay ctr_cyc_cam_diag_ivvt and with warm oil;
   between 1, 2 and 4 the oil temperature over the speed map and the cam
   adaptation (lv_dc_rbm bit 15, lv_cam_ad_di_ivvt bits 0/1) decide. */
void IVVT_State_Transition(void)
{
    switch (st) {
    case 0:
        if (TST(lv_diag_trip_avl_ivvt, 1)) {
            to(3, 0x0A);
        } else if (TST(lv_ct, 13) && ivvt_dly == 0 && toil >= c_toil_min_ivvt && !vb_out()) {
            to(1, 0x09);
        } else if (ivvt_dly > 0) {
            ivvt_dly--;
        }
        break;
    case 1:
        if (TST(lv_diag_trip_avl_ivvt, 1))
            to(3, 0x0D);
        else if (oil_cold() || vb_out())
            to(0, 0x0E);
        else if (!TST(lv_dc_rbm, 15))
            to(4, 0x0C);
        else if ((unsigned char)Sat_Sub_U8(
                     Get_IP_Byte_2D_Table_DWord_YByte(IP_TOIL_RED, n_32), c_toil_hys_ivvt) > toil)
            to(2, 0x0B);
        break;
    case 4:
        if (TST(lv_diag_trip_avl_ivvt, 1))
            to(3, 0x04);
        else if (oil_cold() || vb_out())
            to(0, 0x01);
        else if (TST(lv_dc_rbm, 15) && st_tran == 0x0C)
            to(1, 0x02);
        else if (st_tran == 0x05 && (TST(lv_cam_ad_di_ivvt, 1) || !TST(lv_cam_ad_di_ivvt, 0)))
            to(2, 0x03);
        break;
    case 2:
        if (TST(lv_diag_trip_avl_ivvt, 1))
            to(3, 0x06);
        else if (oil_cold() || vb_out())
            to(0, 0x07);
        else if (Get_IP_Byte_2D_Table_DWord_YByte(IP_TOIL_RED, n_32) < toil)
            to(1, 0x08);
        else if (TST(lv_cam_ad_di_ivvt, 0))
            to(4, 0x05);
        break;
    default:
        st = 3;
        break;
    }
}

void Set_IVVT_Released(void)
{
    _putbit(1, lv_ct, 13);
}
