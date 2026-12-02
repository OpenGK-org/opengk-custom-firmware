/*
 * Immobiliser: the communication DTC (record 0D530H), the SMARTRA
 * authentication start and its bookkeeping afterwards (the SDR event
 * counters, the fast-key window, the security delay), the warning lamp
 * request and its delay, the PWM output while the lamp test runs, and the
 * ignition delay that holds injection off. Replaces imob_warn.a66.
 * Imob_SetFmy_2's PWM value is the high word of a product by 0 or FF5CH,
 * as the assembly's MULU (it also read 0FF1CH into R5 and left MDL/MDH
 * set: Imob_SetFmy_2, Imob_WarnLamp_Dly and Imob_Ign_Delay are reached
 * through pointer tables, and no caller reads registers afterwards,
 * tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");
void SMARTRA_auth_begin(void) __asm__("SMARTRA_AUTH_BEGIN");
void SMARTRA_auth_post_update(void) __asm__("SMARTRA_AUTH_POST_UPDATE");
void Imob_Update_WarnLamp(unsigned code) __asm__("IMOB_UPDATE_WARNLAMP");
void Imob_WarnLamp_Dly(void) __asm__("IMOB_WARNLAMP_DLY");
void Imob_SetFmy_2(void) __asm__("IMOB_SETFMY_2");
void Imob_Ign_Delay(void) __asm__("IMOB_IGN_DELAY");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define fmy lv_fmy_imob
#define bw imob_bw
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)

void Imob_DTC_update_comms(void)
{
    if (TST(fmy, 5))
        U8(dtc_test_result) = 1;
    if (TST(bw, 11))
        U8(dtc_test_result) = 4;
    if (TST(fmy, 4) || TST(fmy, 14))
        U8(dtc_test_result) = 8;
    DTC_Update_Immediate(0xD530, 0x590E);
    _putbit(TST(dtc_status_work, 6), lv_can_bus_off_err, 0);
    if (U8(imob_d53a) & 0x20)
        U16(dtc_st_grp_can) &= 0xFFFE;
}

void SMARTRA_auth_begin(void)
{
    if (!TST(lv_conf_mis, 8))
        return;
    if (U8(imob_sdr_ctr) == 1) {
        U8(imob_c296) = U8(imob_c295);
        _putbit(1, lv_er_carb_b4, 0);
        _putbit(0, fmy, 15);
        U8(imob_c297) = 0;
        U8(imob_c295) = 0;
    } else {
        U8(diag_c283) = 0;
    }
    if (TST(fmy, 1))
        _putbit(0, bw, 2);
    U8(imob_c298) = c_dly_secu_a_imob;
    _putbit(0, fmy, 13);
    if ((TST(lv_ecu_err, 15) || TST(bw, 11) || TST(lv_im_acin, 3)) && !TST(fmy, 12) && !TST(bw, 2))
        _putbit(1, bw, 9);
    if (U16(imob_ca44) != 0)
        U16(g_f974) = 1;

    /* a key turned again within the fast-key window */
    if (imob_data_ram_state_imob == 2 && U8(imob_c292) != 0) {
        if (U8(imob_c292) > c_key_fast_min2_imob && U8(imob_c292) < c_key_fast_max2_imob)
            _putbit(1, fmy, 9);
        U8(imob_c292) = 0;
    }

    _putbit(0, fmy, 10);
    ans_err_com_imob = 0;
    _putbit(0, fmy, 11);
    U8(imob_c28f) = c_max_ack_imob;
    U8(imob_new_key0) = 0;
    U8(imob_new_key1) = 0;
    U8(imob_new_key2) = 0;
    U8(imob_new_key3) = 0;
    _putbit(0, fmy, 0);
    _putbit(0, lv_carb_err, 15);
    if (U8(imob_ca2a) == 1) {
        Imob_Update_WarnLamp(0);
        U8(imob_ca2a) = 0;
        U8(smartra_cmd) = 0;
        _putbit(1, bw, 8);
    } else {
        U8(smartra_cmd) = 1;
        _putbit(0, bw, 10);
    }
    key_state_imob = 0;
    U8(smartra_proto_step) = 1;
    U8(imob_resp_ready) = c_max_dly_act_imob;
}

void SMARTRA_auth_post_update(void)
{
    if (!TST(lv_conf_mis, 8))
        return;
    U8(imob_c297) = U8(imob_c295);
    _putbit(1, fmy, 15);
    _putbit(0, lv_er_carb_b4, 0);
    U8(imob_c296) = 0;
    U8(imob_c295) = 0;
    _putbit(0, bw, 4);
    _putbit(0, fmy, 9);
    if (imob_data_ram_state_imob == 2 && U8(imob_ca2a) == 0) {
        if (U8(imob_c292) > c_key_fast_max1_imob) {
            U8(imob_c292) = 0xFF;
        } else {
            U8(imob_c292) = 0;
            Imob_Update_WarnLamp(c_key_fast_max2_imob / 10U + 2);
        }
    }

    /* the SDR event counters */
    if (TST(bw, 8) && U8(smartra_cmd) == 0)
        imob_data_ram_ctr_sdr_1_imob++;
    if (ans_err_com_imob != 0)
        imob_data_ram_ctr_sdr_2_imob++;
    imob_data_ram_ctr_sdr_3_imob++;
    if (key_state_imob == 2 && TST(fmy, 0))
        imob_data_ram_ctr_sdr_4_imob++;

    _putbit(0, fmy, 12);
    if (imob_data_ram_state_imob == 1 && TST(bw, 1) && U8(imob_ca2a) == 0) {
        _putbit(1, bw, 2);
        U8(imob_c290) = 0;
        Imob_Update_WarnLamp(c_dly_secu_2_imob + 2U);
    } else {
        _putbit(1, bw, 8);
    }
    _putbit(0, fmy, 13);
}

/* the lamp on for a code (the longest kept in lv_lam_ca46) or off;
   pwl_dly_ctr counts the requests that hold it */
void Imob_Update_WarnLamp(unsigned code)
{
    if (code != 0) {
        if (code > U16(lv_lam_ca46))
            U16(lv_lam_ca46) = code;
        _putbit(1, bw, 3);
        if (!TST(fmy, 3)) {
            pwl_dly_ctr++;
            _putbit(1, fmy, 3);
        }
    } else {
        _putbit(0, bw, 3);
        if (TST(fmy, 3)) {
            if (pwl_dly_ctr != 0)
                pwl_dly_ctr--;
            _putbit(0, fmy, 3);
        }
    }
}

void Imob_WarnLamp_Dly(void)
{
    if (U16(lv_lam_ca46) == 0)
        Imob_Update_WarnLamp(0);
    else
        U16(lv_lam_ca46)--;
}

/* the lamp output's PWM: base x FF5CH / 10000H on, 0 off */
static void pwm(int on)
{
    if (!TST(state_out_req, 10))
        U16(imob_f9de) = on ? (unsigned)(((unsigned long)U16(imob_pwm_base) * 0xFF5CU) >> 16) : 0;
    _putbit(on, fmy, 8);
}

/* the lamp test: imob_ca44 calls, blinking with fmy bit 6 */
void Imob_SetFmy_2(void)
{
    unsigned n = U16(imob_ca44);

    if (n != 0 && TST(can_fd58, 9) && TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        pwm(!(TST(fmy, 6) && (n & 1)));
        U16(imob_ca44)--;
        U16(g_f974) = 5;
    } else {
        pwm(0);
    }
}

void Imob_Ign_Delay(void)
{
    U16(lv_imob_init_done) = 1;
    if (!TST(bw, 8)) {
        U8(t_ign_dly_imob) = c_ign_dly_imob;
        U8(imob_c286) = 0;
        U8(lv_sched_diag_inh) &= 0xFD;
        return;
    }
    U8(imob_c286) = 0x0F;
    if (TST(lv_conf_mis, 2))
        U8(msk_inj_cyl_ok) = inh_iv_as | inh_iv_mis | 0x0F;
    else
        U8(msk_inj_cyl_ok) = inh_iv_as | U8(lv_iga_c2ea) | 0x0F;
    if (U8(t_ign_dly_imob) != 0)
        U8(t_ign_dly_imob)--;
    else if (imob_data_ram_state_imob != 3)
        U8(lv_sched_diag_inh) |= 2;
}
