/*
 * Immobilizer: the control data kept for the NVM copy (speed, bits and
 * their checksum, the timers), the RAM state's tick (the activation delay,
 * the security delay, the learn timeout) and the event log entries; and
 * the command failure and limp-home handling by the RAM
 * state (0 the reset, 1 the limp-home code entry, 2 the learn result, 3/4
 * the run-time check, others the family DTC). In state 1 with an error
 * (lv_ecu_err bit 15, imob_bw bit 11, lv_fmy_imob bit 11) and limp-home
 * not yet active, one step of the code entry by state_lih_imob, the code
 * keyed in with the ignition (Imob_Ign_On/Off time the turns: t_on_lih_imob
 * on, t_off_lih_imob off): 0 its start, 1 the first turn on, 2 a digit,
 * 3 a turn counted, 4 the pause after a turn, 5 the code checked (lv_fmy_imob bit 1 the limp-home
 * active, three wrong codes lock it). Then the warning lamp, the end of
 * limp-home, the security wait's start and the security speed; then the
 * run-time command state machine (smartra_cmd 0-7) with its retries.
 *
 * The assembly was imob_fail.a66's two `JMPI` dispatches (the tables at
 * 4902H and 490CH, data_0xa0500.a66) into labels inside imob_smartra.a66,
 * and imob_smartra.a66's own (4918H) into arms that end in imob_fmy.c's
 * tails; that kept both in assembly. Here the dispatches are switches over
 * near functions and calls of the far arms and tails; the tables still
 * hold the offsets (nothing jumps through them now), so this stays at
 * imob_fail.a66's place in the layout. Called from the task table (far);
 * nothing reads registers afterwards. Replaces imob_fail.a66 and
 * imob_smartra.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "nvm.h"
#include "asw/imob/imob.h"
#include "asw/sys/sys.h"
#include "bits.h"
#include "evlog.h"

void Imob_CmdFail_WarnLamp(void) __asm__("IMOB_CMDFAIL_WARNLAMP");
void _near Imob_State_Dispatch(void) __asm__("IMOB_STATE_DISPATCH");
void _near Imob_Lih_Start(void) __asm__("IMOB_LIH_START");
void _near Imob_Lih_First_Press(void) __asm__("IMOB_LIH_FIRST_PRESS");
void _near Imob_Lih_Pause(void) __asm__("IMOB_LIH_PAUSE");
void _near Imob_Lih_Digit(void) __asm__("IMOB_LIH_DIGIT");
void _near Imob_Lih_Press(void) __asm__("IMOB_LIH_PRESS");
void _near Imob_Learn_Result(void) __asm__("IMOB_LEARN_RESULT");
void _near Imob_LockState(void) __asm__("IMOB_LOCKSTATE");
void _near Imob_LimpHome_Check(void) __asm__("IMOB_LIMPHOME_CHECK");
void _near Imob_Cmd_Dispatch(void) __asm__("IMOB_CMD_DISPATCH");
void _near SMARTRA_runtime_cmd_sm(void) __asm__("SMARTRA_RUNTIME_CMD_SM");
void _near SMARTRA_cmd_Init(void) __asm__("SMARTRA_CMD_INIT");
void _near SMARTRA_eval_comms_result(void) __asm__("SMARTRA_EVAL_COMMS_RESULT");
void _near SMARTRA_cmd_RuntimeAuth(void) __asm__("SMARTRA_CMD_RUNTIMEAUTH");
void Imob_Ctl_Data(void) __asm__("IMOB_CTL_DATA");
void Imob_State_Tick(void) __asm__("IMOB_STATE_TICK");
void Queue_Imob_Comms_Check(void) __asm__("QUEUE_IMOB_COMMS_CHECK");

#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define FMY  lv_fmy_imob
#define BW   imob_bw
#define CARB lv_er_carb_b4
#define STEP U8(state_lih_imob)
#define CMD  U8(smartra_cmd)

static void log_event(unsigned char e)
{
    evlog_mid(e);
}

void Imob_Ctl_Data(void)
{
    U16(tmr_imob_ctl_data) = 1;
    if (imob_data_ram_state_imob == 2 && U8(ctr_key_fast_imob) < 0xFF)
        U8(ctr_key_fast_imob)++;
    if (U8(imob_resp_ready) > 0)
        U8(imob_resp_ready)--;
    imob_data_ctl_n_32_imob = n_32;
    imob_data_ctl_vs_imob = vs;
    _putbit(TST(lv_cam_err, 7), imob_bw, 0);
    U16(bw_imob_nvm) = imob_bw & 0x0F1F;
    /* 8 bytes from 0E7E2H (page 3) */
    U16(cks_imob_nvm) = xor_routine(0x27E2, 3, 8);
    if (U8(ctr_t_lih_imob) < 0xFF)
        U8(ctr_t_lih_imob)++;
    if (TST(lv_fmy_imob, 1)) {
        /* every other call (the toggled bit clear): the learn timer */
        _putbit(!TST(lv_er_carb_b4, 1), lv_er_carb_b4, 1);
        if (U16(ctr_dly_lih_imob) > 0 && !TST(lv_er_carb_b4, 1))
            U16(ctr_dly_lih_imob)--;
    }
    if (!TST(imob_bw, 8) && TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        _putbit(0, lv_fmy_imob, 6);
        U16(ctr_lamp_imob) = 1;
        U16(tmr_imob_lamp) = 1;
    }
}

void Imob_State_Tick(void)
{
    U16(tmr_imob_state) = 1;
    log_event(0x3D);
    if (imob_data_ram_state_imob == 4) {
        if (U16(ctr_dly_lock_imob) == 0) {
            Imob_Update_WarnLamp(0);
            U8(ctr_imob_nvm_1) = 0;
            U8(ctr_imob_nvm_2) = 0;
            imob_data_ram_state_imob = 1;
            U8(imob_sdr_ctr) = U8(imob_sdr_ctr_save);
            U8(smartra_cmd) = 1;
            U8(imob_resp_ready) = c_max_dly_act_imob;
        } else {
            U16(ctr_dly_lock_imob)--;
        }
    }
    if (!TST(lv_ecu_stat, 9) && TST(imob_bw, 2)) {
        if (U8(ctr_dly_secu_2_imob) < c_dly_secu_2_imob) {
            U8(ctr_dly_secu_2_imob)++;
        } else {
            Imob_Update_WarnLamp(0);
            U16(ctr_lamp_imob) = 0;
            _putbit(0, imob_bw, 2);
            _putbit(1, imob_bw, 8);
            _putbit(0, lv_fmy_imob, 1);
        }
    }
    if (!TST(lv_fmy_imob, 13) && !TST(imob_bw, 8) && TST(lv_ecu_stat, 9) && n_32 == 0 && !TST(lv_fmy_imob, 1)) {
        if (U8(ctr_dly_secu_a_imob) == 0)
            _putbit(1, lv_fmy_imob, 13);
        else
            U8(ctr_dly_secu_a_imob)--;
    }
}

void Queue_Imob_Comms_Check(void)
{
    U16(tmr_imob_comms) = 1;
    log_event(0x39);
    log_event(0x3A);
}

/* the limp-home timer (in 5ths) and its start */
static void lih_timer(unsigned char t)
{
    U16(ctr_lamp_imob) = (unsigned)t / 5;
    U16(tmr_imob_lamp) = 1;
}

/* step 0: the entry starts (the ignition on) */
void _near Imob_Lih_Start(void)
{
    if (!TST(lv_ecu_stat, 9))
        return;
    U16(pin_lih_imob) = 0;
    U8(ctr_turn_lih_imob) = 0;
    U8(ctr_digit_lih_imob) = 0;
    _putbit(0, FMY, 15);
    _putbit(0, CARB, 0);
    U8(ctr_t_lih_imob) = 0;
    _putbit(1, FMY, 6);
    lih_timer(c_dly_lih_5_imob);
    STEP = 1;
}

/* step 1: the first turn on, long enough */
void _near Imob_Lih_First_Press(void)
{
    if (!TST(FMY, 15) || U8(imob_sdr_ctr) != 1)
        return;
    if (U8(t_on_lih_imob) > c_dly_lih_min_1_imob) {
        STEP = 4;
        _putbit(0, FMY, 15);
    } else {
        STEP = 0;
    }
}

/* step 4: the ignition off after a turn: a digit's end, or the next turn */
void _near Imob_Lih_Pause(void)
{
    if (!TST(CARB, 0))
        return;
    if (U8(t_off_lih_imob) <= c_dly_lih_min_4_imob) {
        STEP = 0;
    } else if (U8(t_off_lih_imob) < c_dly_lih_max_4_imob) {
        STEP = 3;
        _putbit(0, FMY, 6);
        lih_timer(c_dly_lih_max_3_imob);
        _putbit(0, CARB, 0);
    } else {
        STEP = U8(ctr_turn_lih_imob) != 0 ? 2 : 0;
    }
}

/* step 2: a digit (the turns counted) into the code; four digits end it */
void _near Imob_Lih_Digit(void)
{
    if (!TST(CARB, 0))
        return;
    U8(ctr_digit_lih_imob)++;
    U16(pin_lih_imob) = U16(pin_lih_imob) << 4 | U8(ctr_turn_lih_imob);
    U8(ctr_turn_lih_imob) = 0;
    if (U8(ctr_digit_lih_imob) > 3) {
        STEP = 5;
    } else if (U8(t_off_lih_imob) > c_dly_lih_min_2_imob && U8(t_off_lih_imob) < c_dly_lih_max_2_imob) {
        STEP = 3;
        _putbit(0, CARB, 0);
        _putbit(0, FMY, 6);
        lih_timer(c_dly_lih_max_3_imob);
    } else {
        STEP = 0;
    }
}

/* step 3: a turn on counted (up to nine), the lamp's answer */
void _near Imob_Lih_Press(void)
{
    if (!TST(FMY, 15))
        return;
    if (U8(t_on_lih_imob) > c_dly_lih_min_3_imob && U8(t_on_lih_imob) < c_dly_lih_max_3_imob) {
        U8(ctr_turn_lih_imob)++;
        if (U8(ctr_turn_lih_imob) < 10) {
            STEP = 4;
            Imob_Update_WarnLamp(c_dly_lih_max_4_imob / 10U + 2);
        } else {
            U8(ctr_turn_lih_imob) = 0;
            STEP = 2;
            Imob_Update_WarnLamp(c_dly_lih_max_2_imob / 10U + 2);
        }
        _putbit(0, FMY, 15);
    } else {
        STEP = 0;
    }
    /* the lamp's PWM base scaled by 0 (the OEM's MULU by #0) */
    if (!TST(state_out_req, 10))
        U16(imob_pwm_cmp) = 0;
    _putbit(0, FMY, 8);
}

/* step 5: the code against the stored one; three wrong ones lock */
void _near Imob_LockState(void)
{
    _putbit(0, FMY, 15);
    _putbit(0, CARB, 0);
    if (U8(ctr_imob_nvm_2) < 3 && U16(pin_lih_imob) == U16(imob_sdr_b5)) {
        _putbit(1, FMY, 1);
        _putbit(0, FMY, 2);
        _putbit(0, FMY, 7);
        U16(ctr_dly_lih_imob) = c_dly_lih_imob;
        Imob_Update_WarnLamp(c_dly_lih_imob / 5U + 2);
        U8(ctr_imob_nvm_2) = 0;
    } else {
        _putbit(0, FMY, 1);
        if (U8(ctr_imob_nvm_2) >= 2) {
            imob_data_ram_state_imob = 4;
            U8(imob_sdr_ctr_save) = U8(imob_sdr_ctr);
            U8(imob_sdr_ctr) = 4;
            Imob_Update_WarnLamp(c_dly_lock_imob * 60U + 2);
            U16(ctr_dly_lock_imob) = c_dly_lock_imob * 60U;
        }
        if (U8(ctr_imob_nvm_2) < 0xFF)
            U8(ctr_imob_nvm_2)++;
    }
    STEP = 0;
}

void _near SMARTRA_eval_comms_result(void)
{
    SMARTRA_flush_RX_buffers();
    CMD = 2;
    U8(smartra_send_state) = 1;
    Imob_Cmd_After_Exchange();
}

/* command 1: the presence query */
void _near SMARTRA_cmd_Init(void)
{
    _putbit(0, FMY, 0);
    if (!TST(smartra_comms_status, 12)) {
        Imob_Cmd_After_Exchange();
        return;
    }
    U8(smartra_frame_buf) = 2;
    U8(smartra_tx_cmd) = 6;
    SMARTRA_eval_comms_result();
}

/* command 2: the run-time authentication */
void _near SMARTRA_cmd_RuntimeAuth(void)
{
    SMARTRA_runtime_auth_sm();
    Imob_Cmd_After_Exchange();
}

/* the run-time command state machine: a retry after a communication
   error, stopped with the ignition off */
void _near Imob_Cmd_Dispatch(void)
{
    if (imob_data_ram_state_imob == 1 && TST(FMY, 1))
        CMD = 5;
    if (U8(smartra_send_state) == 1 && U8(ctr_ack_imob) > 1 &&
        (TST(smartra_comms_status, 13) || TST(smartra_comms_status, 14) || TST(smartra_comms_status, 15) ||
         TST(lv_err_com_resp_imob, 0))) {
        U8(ctr_ack_imob)--;
        SMARTRA_clear_comms_timeout_flags();
        CMD = 1;
    }
    if (!TST(lv_ecu_stat, 9) && CMD != 0) {
        CMD = 0;
        if (!TST(BW, 2))
            _putbit(1, BW, 8);
    }
    switch (CMD) {
    case 0: Imob_Cmd_After_Exchange(); break;
    case 1: SMARTRA_cmd_Init(); break;
    case 2: SMARTRA_cmd_RuntimeAuth(); break;
    case 3: Diag_DTC_Imob(); break;
    case 4: SMARTRA_cmd_Arm(); break;
    case 5: SMARTRA_cmd_Arm_2(); break;
    case 6: Diag_DTC_Imob_D(); break;
    case 7: Imob_CommErr_DTC(); break;
    default: Imob_Cmd_Default(); break;
    }
}

/* the warning lamp in limp-home, its end, the security wait and speed */
void _near Imob_LimpHome_Check(void)
{
    if (TST(FMY, 1) && !TST(lv_cdn_diag_maf_dif_ch_int, 11))
        _putbit(1, FMY, 7);
    if (TST(FMY, 7) && TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        _putbit(0, FMY, 7);
        U16(ctr_dly_lih_imob) = c_dly_lih_imob;
        Imob_Update_WarnLamp(c_dly_lih_imob / 5U + 2);
    }
    if (TST(FMY, 1) && !TST(FMY, 7) && U16(ctr_dly_lih_imob) == 0 && !TST(FMY, 12) && !TST(BW, 2)) {
        _putbit(0, FMY, 2);
        _putbit(0, FMY, 1);
        _putbit(0, BW, 1);
        _putbit(1, BW, 8);
    }
    if (TST(FMY, 13) && n_32 != 0 && U8(imob_e7c6) == 0 && CMD == 0) {
        U8(ctr_dly_secu_a_imob) = c_dly_secu_a_imob;
        _putbit(0, FMY, 13);
        U8(imob_resp_ready) = c_max_dly_act_imob;
        CMD = 1;
    }
    if (TST(BW, 9) && !TST(FMY, 1)) {
        if (U8(imob_data_ctl_vs_imob) > c_vs_secu_b_imob || TST(BW, 0)) {
            if (U8(imob_data_ctl_n_32_imob) <= c_n_secu_b_imob)
                _putbit(1, BW, 8);
        } else {
            _putbit(1, BW, 8);
        }
    }
    Imob_Cmd_Dispatch();
}

/* state 2: the learn result */
void _near Imob_Learn_Result(void)
{
    _putbit(0, FMY, 2);
    _putbit(0, FMY, 1);
    if (TST(BW, 4)) {
        _putbit(0, BW, 8);
        _putbit(1, BW, 1);
    } else {
        _putbit(1, BW, 8);
        _putbit(0, BW, 1);
    }
    Imob_Cmd_Dispatch();
}

/* states 3 and 4: the run-time check */
void _near SMARTRA_runtime_cmd_sm(void)
{
    _putbit(0, FMY, 2);
    _putbit(0, FMY, 1);
    _putbit(0, BW, 1);
    _putbit(1, BW, 8);
    Imob_Cmd_Dispatch();
}

/* states 1-4 */
void _near Imob_State_Dispatch(void)
{
    switch (imob_data_ram_state_imob) {
    case 1:
        if ((TST(lv_ecu_err, 15) || TST(BW, 11) || TST(FMY, 11)) && !TST(FMY, 1)) {
            switch (STEP) {
            case 0: Imob_Lih_Start(); break;
            case 1: Imob_Lih_First_Press(); break;
            case 2: Imob_Lih_Digit(); break;
            case 3: Imob_Lih_Press(); break;
            case 4: Imob_Lih_Pause(); break;
            case 5: Imob_LockState(); break;
            default: break;
            }
        }
        Imob_LimpHome_Check();
        break;
    case 2: Imob_Learn_Result(); break;
    case 3:
    case 4: SMARTRA_runtime_cmd_sm(); break;
    default: Imob_Cmd_Dispatch(); break;
    }
}

void Imob_CmdFail_WarnLamp(void)
{
    if (imob_data_ram_state_imob > 4)
        Imob_DTC_Fmy();
    else if (imob_data_ram_state_imob == 0)
        Reset_lv_fmy_imob();
    else
        Imob_State_Dispatch();
}
