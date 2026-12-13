/*
 * A/C compressor request handling: the request delay state machine's
 * arms (state_acc_dly 1 by vehicle speed, 2 by altitude, 8 the off delay,
 * each through AccInDelay_SetIfLonger, whose USR0 result says it took the
 * longer delay), the request controller (lv_act_aj bits 11/12, the A/C
 * timers), the configuration bit (lv_conf_mis bit 13, kept in the NVM
 * block at 640H) and its save. Replaces tooth_ac.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/accin/accin.h"
#include "asw/tooth/tooth.h"
#include "bits.h"

#define err lv_crk_tooth_err
#define aj lv_act_aj
#define ac_conf ZS_U8(conf_ac_nvm)

void Restore_Conf_AC(void)
{
    unsigned char v = NVM_U8(0x640);

    ac_conf = v;
    if (TST(lv_ecu_stat, 2) || v != 0) {
        ac_conf = 1;
        PUTFLAG(1, lv_conf_acc);
    } else {
        ac_conf = 0;
    }
}

void NVM_Save_s640(void)
{
    nvm_write(0x640, conf_ac_nvm__addr, 1);
}

/* a change is deferred (bit 1) while traction control asks, or while one
   is pending and the gear-shift delay hasn't run out (as tooth_ac_2.c) */
static int deferred(void)
{
    return FLAG(lv_gs_act) || (TST(err, 1) && !TST(err, 2));
}

static void request_on(void)
{
    if (TST(aj, 12) || state_acc_dly != 0) {
        _putbit(0, err, 1);
    } else if (deferred()) {
        _putbit(1, err, 1);
    } else {
        _putbit(0, err, 1);
        _putbit(1, aj, 12);
        if (TST(aj, 14)) {
            _putbit(1, aj, 11);
        } else if (FLAG(lv_im_rly_accout)) {
            ZS_U16(tmr_accin_dly_3) = 0;
            _putbit(1, aj, 11);
        } else {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
            ZS_U16(tmr_accin_dly_2) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_2__n_32));
        }
    }
}

static void request_off(void)
{
    if (!TST(aj, 12)) {
        _putbit(0, err, 1);
    } else if (deferred()) {
        _putbit(1, err, 1);
    } else {
        _putbit(0, err, 1);
        _putbit(0, aj, 12);
        if (TST(aj, 14)) {
            _putbit(0, aj, 11);
        } else if (FLAG(lv_im_rly_accout)) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
            ZS_U16(tmr_accin_dly_3) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_3__n_32));
        } else {
            ZS_U16(tmr_accin_dly_2) = 0;
            _putbit(0, aj, 11);
        }
    }
}

void AcComp_AccIn_Ctl(void)
{
    if (!FLAG(lv_conf_acc)) {
        if (FLAG(lv_im_acin) || FLAG(lv_im_accin)) {
            ac_conf = 1;
            PUTFLAG(1, lv_conf_acc);
        }
        return;
    }
    if (!FLAG(lv_es) && !FLAG(lv_st)) {
        /* a new request after the start delay ends the altitude delay */
        if (FLAG(lv_im_acin) && !TST(err, 0) && t_ast > c_acin_dly_4 && state_acc_dly == 2) {
            ZS_U16(tmr_accin_dly) = 0;
            t_accin_dly = 0;
            state_acc_dly = 0;
        }
        if (FLAG(lv_im_acin) && FLAG(lv_im_accin) && !TST(aj, 15) && !TST(err, 4) && !TST(err, 5))
            request_on();
        else
            request_off();
    }
    _putbit(FLAG(lv_im_acin), err, 0);
}

void AcComp_AccIn_Alt(void)
{
    unsigned dly;

    if (!FLAG(lv_conf_acc))
        return;
    if (amp_ad < c_amp_ad_accin_dly_4 || FLAG(lv_maf_err)) {
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_st_accin_dly_4), tco_st);
        Get_IP_Byte_X_Axis(CAL_AT(ldp_tia_st_accin_dly_4), tia_st);
        dly = Get_IP_Word_3D_Table(CAL_AT(ip_accin_dly_4));
    } else {
        Get_Byte_Y_Axis(CAL_AT(ldpm_tco_st_accin_dly_4), tco_st);
        dly = Read_Word_Far(CAL_AT(id_accin_dly_4__tco_st));
    }
    if (AccInDelay_SetIfLonger(dly))
        state_acc_dly = 2;
}

void AcComp_AccIn_VS(void)
{
    if (!FLAG(lv_conf_acc) || vs >= c_accin_vs_max) {
        _putbit(0, err, 1);
        return;
    }
    if (deferred()) {
        _putbit(1, err, 1);
        return;
    }
    _putbit(0, err, 1);
    if (AccInDelay_SetIfLonger(c_accin_dly_1))
        state_acc_dly = 1;
}

void AcComp_AccIn_OffDelay(void)
{
    if (FLAG(lv_conf_acc) && ZS_U8(tps_grd_abs) > c_tps_grd_accin_off && !FLAG(lv_ct) &&
        vs < c_vs_accin_off && n_32 < c_n_accin_off && t_accin_off_dly == 0 &&
        AccInDelay_SetIfLonger(c_accin_dly_6)) {
        state_acc_dly = 8;
        if (c_t_accin_off_dly != 0) {
            t_accin_off_dly = c_t_accin_off_dly;
            ZS_U16(tmr_accin_off_dly) = 1;
        }
    }
}
