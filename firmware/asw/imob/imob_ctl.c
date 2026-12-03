/*
 * Immobilizer: the control data kept for the NVM copy (speed, bits and
 * their checksum, the timers), the RAM state's tick (the activation delay,
 * the security delay, the learn timeout) and the event log entries.
 *
 * Split from imob_fail.a66, which keeps Imob_CmdFail_WarnLamp and
 * Diag_DTC_dd506 (`JMPI` tables into imob_smartra's labels). Callers read
 * nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void Imob_Ctl_Data(void) __asm__("IMOB_CTL_DATA");
void Imob_State_Tick(void) __asm__("IMOB_STATE_TICK");
void Log_Event_f948(void) __asm__("LOG_EVENT_F948");
void Imob_Update_WarnLamp(unsigned code) __asm__("IMOB_UPDATE_WARNLAMP");
unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)

static void log_event(unsigned char e)
{
    ((unsigned char *)0xF64EU)[U8(tq_mid_wr)] = e;
    U8(tq_mid_wr) = (U8(tq_mid_wr) + 1) & 0x1F;
    if (U8(tq_mid_wr) == U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        U8(tq_mid_rd) = (U8(tq_mid_rd) + 1) & 0x1F;
    }
}

void Imob_Ctl_Data(void)
{
    U16(req_imob_b) = 1;
    if (imob_data_ram_state_imob == 2 && U8(imob_c292) < 0xFF)
        U8(imob_c292)++;
    if (U8(imob_resp_ready) > 0)
        U8(imob_resp_ready)--;
    imob_data_ctl_n_32_imob = n_32;
    imob_data_ctl_vs_imob = vs;
    _putbit(TST(lv_cam_err, 7), imob_bw, 0);
    U16(bw_imob_nvm) = imob_bw & 0x0F1F;
    /* 8 bytes from 0E7E2H (page 3) */
    U16(cks_imob_nvm) = xor_routine(0x27E2, 3, 8);
    if (U8(imob_c295) < 0xFF)
        U8(imob_c295)++;
    if (TST(lv_fmy_imob, 1)) {
        /* every other call (the toggled bit clear): the learn timer */
        _putbit(!TST(lv_er_carb_b4, 1), lv_er_carb_b4, 1);
        if (U16(imob_ca42) > 0 && !TST(lv_er_carb_b4, 1))
            U16(imob_ca42)--;
    }
    if (!TST(imob_bw, 8) && TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
        _putbit(0, lv_fmy_imob, 6);
        U16(imob_ca44) = 1;
        U16(g_f974) = 1;
    }
}

void Imob_State_Tick(void)
{
    U16(req_imob_c) = 1;
    log_event(0x3D);
    if (imob_data_ram_state_imob == 4) {
        if (U16(imob_ca40) == 0) {
            Imob_Update_WarnLamp(0);
            U8(ctr_imob_nvm_1) = 0;
            U8(ctr_imob_nvm_2) = 0;
            imob_data_ram_state_imob = 1;
            U8(imob_sdr_ctr) = U8(lv_crank_c289);
            U8(smartra_cmd) = 1;
            U8(imob_resp_ready) = c_max_dly_act_imob;
        } else {
            U16(imob_ca40)--;
        }
    }
    if (!TST(can_fd58, 9) && TST(imob_bw, 2)) {
        if (U8(imob_c290) < c_dly_secu_2_imob) {
            U8(imob_c290)++;
        } else {
            Imob_Update_WarnLamp(0);
            U16(imob_ca44) = 0;
            _putbit(0, imob_bw, 2);
            _putbit(1, imob_bw, 8);
            _putbit(0, lv_fmy_imob, 1);
        }
    }
    if (!TST(lv_fmy_imob, 13) && !TST(imob_bw, 8) && TST(can_fd58, 9) && n_32 == 0 && !TST(lv_fmy_imob, 1)) {
        if (U8(imob_c298) == 0)
            _putbit(1, lv_fmy_imob, 13);
        else
            U8(imob_c298)--;
    }
}

void Log_Event_f948(void)
{
    U16(req_imob_a) = 1;
    log_event(0x39);
    log_event(0x3A);
}
