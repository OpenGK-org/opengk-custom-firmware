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

void Set_lv_conf_mis(void) __asm__("SET_LV_CONF_MIS");
void NVM_Save_s640(void) __asm__("NVM_SAVE_S640");
void AcComp_AccIn_Ctl(void) __asm__("ACCOMP_ACCIN_CTL");
void AcComp_AccIn_Alt(void) __asm__("ACCOMP_ACCIN_ALT");
void AcComp_AccIn_VS(void) __asm__("ACCOMP_ACCIN_VS");
void AcComp_AccIn_OffDelay(void) __asm__("ACCOMP_ACCIN_OFFDELAY");
_Bool AccInDelay_SetIfLonger(unsigned v) __asm__("ACCINDELAY_SETIFLONGER");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define err lv_crk_tooth_err
#define aj lv_act_aj
#define ac_conf ZS_U8(g_f99d)

void Set_lv_conf_mis(void)
{
    unsigned char v = NVM_U8(0x640);

    ac_conf = v;
    if (TST(can_fd58, 2) || v != 0) {
        ac_conf = 1;
        _putbit(1, lv_conf_mis, 13);
    } else {
        ac_conf = 0;
    }
}

void NVM_Save_s640(void)
{
    nvm_write(0x640, g_f99d__addr, 1);
}

/* a change is deferred (bit 1) while traction control asks, or while one
   is pending and the gear-shift delay hasn't run out (as tooth_ac_2.c) */
static int deferred(void)
{
    return TST(lv_asr_req, 5) || (TST(err, 1) && !TST(err, 2));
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
        } else if (TST(state_out_fault, 14)) {
            ZS_U16(lv_isc_f940) = 0;
            _putbit(1, aj, 11);
        } else {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
            ZS_U16(sw_timer_a) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_2__n_32));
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
        } else if (TST(state_out_fault, 14)) {
            Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__accin_dly), n_32);
            ZS_U16(lv_isc_f940) = Get_IP_Word_2D_Table(CAL_AT(ip_accin_dly_3__n_32));
        } else {
            ZS_U16(sw_timer_a) = 0;
            _putbit(0, aj, 11);
        }
    }
}

void AcComp_AccIn_Ctl(void)
{
    if (!TST(lv_conf_mis, 13)) {
        if (TST(lv_im_acin, 4) || TST(imob_fda0, 15)) {
            ac_conf = 1;
            _putbit(1, lv_conf_mis, 13);
        }
        return;
    }
    if (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4)) {
        /* a new request after the start delay ends the altitude delay */
        if (TST(lv_im_acin, 4) && !TST(err, 0) && t_ast > c_acin_dly_4 && state_acc_dly == 2) {
            ZS_U16(g_f962) = 0;
            t_accin_dly = 0;
            state_acc_dly = 0;
        }
        if (TST(lv_im_acin, 4) && TST(imob_fda0, 15) && !TST(aj, 15) && !TST(err, 4) && !TST(err, 5))
            request_on();
        else
            request_off();
    }
    _putbit(TST(lv_im_acin, 4), err, 0);
}

void AcComp_AccIn_Alt(void)
{
    unsigned dly;

    if (!TST(lv_conf_mis, 13))
        return;
    if (amp_ad < c_amp_ad_accin_dly_4 || TST(lv_cam_err, 2)) {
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
    if (!TST(lv_conf_mis, 13) || vs >= c_accin_vs_max) {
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
    if (TST(lv_conf_mis, 13) && ZS_U8(lv_tps_f4b6) > c_tps_grd_accin_off && !TST(lv_ct, 0) &&
        vs < c_vs_accin_off && n_32 < c_n_accin_off && t_accin_off_dly == 0 &&
        AccInDelay_SetIfLonger(c_accin_dly_6)) {
        state_acc_dly = 8;
        if (c_t_accin_off_dly != 0) {
            t_accin_off_dly = c_t_accin_off_dly;
            ZS_U16(g_f964) = 1;
        }
    }
}
