/*
 * Immobilizer (SMARTRA): the run-time authentication, one step per call by
 * smartra_send_state (1-5): the presence echo, the device signature
 * ("MIKR"), the key read and its match against the learnt keys (with the
 * challenge then), the challenge frame, and the response's check. A
 * negative response (15h) aborts (smartra_cmd 7); anything else not
 * understood sets the response error bit.
 *
 * And the challenge generator, a 32-bit linear congruential step over the
 * seed at smartra_lcg_seed (low word) and smartra_lcg_const (high word),
 * stirred with the watchdog counter and the coolant temperature; the new
 * seed is the result (R4:R5), which its callers read. The products are
 * the low 32 bits, as mul32 gives.
 *
 * The assembly dispatched through the table at 493AH (data_0xa0500.a66)
 * into arms ending in its tail L_BDEE0, which popped the R6 it pushed;
 * that kept it in assembly. Here each arm is a near function called from
 * a switch; the table still holds their offsets (nothing jumps through it
 * now), so this module stays where imob_smartra_5.a66 was in the layout.
 * Callers read nothing afterwards (tools/callers.py). Replaces
 * imob_smartra_5.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "asw/imob/imob.h"
#include "asw/sys/sys.h"
#include "bits.h"
#include "evlog.h"

void _near Imob_Handle_FrameR(void) __asm__("IMOB_HANDLE_FRAMER");
void _near Imob_CheckKeySignature(void) __asm__("IMOB_CHECKKEYSIGNATURE");
void _near Imob_ValidateKey(void) __asm__("IMOB_VALIDATEKEY");
void _near SMARTRA_Send_Frame(void) __asm__("SMARTRA_SEND_FRAME");
void _near SMARTRA_rt_VerifyResp(void) __asm__("SMARTRA_RT_VERIFYRESP");
void _near SMARTRA_rt_SetCmdFail(void) __asm__("SMARTRA_RT_SETCMDFAIL");

#define U8(n)  ZS_U8(n)
#define FRAME U8(smartra_frame_buf)         /* the frame's type: 05h positive */
#define CODE  U8(smartra_tx_cmd)            /* its first byte: 15h a NAK */
#define RX    TST(smartra_comms_status, 12) /* a frame received */

unsigned long SMARTRA_gen_challenge_lcg(void)
{
    unsigned long s = ((unsigned long)ZS_U16(smartra_lcg_const) << 16 | ZS_U16(smartra_lcg_seed)) +
                      ZS_U16(ctr_wdt_service);

    s = s * tco * 0x4E6DUL + 0x499602D3UL;
    ZS_U16(smartra_lcg_seed) = (unsigned)s;
    ZS_U16(smartra_lcg_const) = (unsigned)(s >> 16);
    return s;
}

/* a frame that isn't the one expected: a NAK aborts, else an error */
static void unexpected(void)
{
    if (CODE == 0x15)
        U8(smartra_cmd) = 7;
    else
        PUTFLAG(1, lv_err_com_resp_imob);
}

static void send(unsigned char type, unsigned char code, unsigned char state)
{
    FRAME = type;
    CODE = code;
    SMARTRA_flush_RX_buffers();
    U8(smartra_send_state) = state;
}

void _near Imob_Handle_FrameR(void)
{
    key_state_imob = 0;
    if (!RX)
        return;
    if (FRAME == 2 && CODE == 6) {
        /* the echo: ask for the device signature */
        FRAME = 3;
        CODE = 0x52;
        U8(smartra_tx_len) = 1;
        SMARTRA_flush_RX_buffers();
        U8(smartra_send_state) = 2;
        return;
    }
    unexpected();
}

void _near Imob_CheckKeySignature(void)
{
    if (!RX)
        return;
    if (FRAME == 5) {
        key_state_imob = CODE == 0x4D && U8(smartra_tx_len) == 0x49 && U8(smartra_tx_seed) == 0x4B &&
                         U8(smartra_tx_sdr0) == 0x52 ? 2 : 3;
        send(2, 0x4B, 3);
        return;
    }
    if (CODE == 0x15) {
        if (U8(smartra_tx_len) == 4) {
            key_state_imob = 3;
            send(2, 0x4B, 3);
        } else {
            U8(smartra_cmd) = 7;
        }
        return;
    }
    PUTFLAG(1, lv_err_com_resp_imob);
}

static void log_event(unsigned char e)
{
    evlog_mid(e);
}

void _near Imob_ValidateKey(void)
{
    if (!RX)
        return;
    if (FRAME != 5) {
        unexpected();
        return;
    }
    U8(imob_new_key0) = CODE;
    U8(imob_new_key1) = U8(smartra_tx_len);
    U8(imob_new_key2) = U8(smartra_tx_seed);
    U8(imob_new_key3) = U8(smartra_tx_sdr0);
    U8(imob_eeprom_block_sig) = 0xAC;
    _putbit(1, lv_fmy_imob, 0);
    if (imob_data_ram_state_imob == 1 || imob_data_ram_state_imob == 4) {
        /* the key against the four learnt ones (an erased slot is skipped) */
        unsigned char i;

        for (i = 0; i < 4; i++) {
            const unsigned char *k = (const unsigned char *)(imob_key_table__addr + 4U * i);

            if (k[0] == 0xFF && k[1] == 0xFF && k[2] == 0xFF && k[3] == 0xFF)
                continue;
            if (k[0] == U8(imob_new_key0) && k[1] == U8(imob_new_key1) && k[2] == U8(imob_new_key2) &&
                k[3] == U8(imob_new_key3))
                key_state_imob = 1;
        }
    }
    if (imob_data_ram_state_imob == 1) {
        if (key_state_imob == 1) {
            unsigned long ch = SMARTRA_gen_challenge_lcg();

            ZS_U16(imob_resp_len) = (unsigned)ch;
            ZS_U16(imob_resp_b0) = (unsigned)(ch >> 16);
            SMARTRA_load_response_compare((const unsigned char *)q_imob_seed_material__addr, (const unsigned char *)imob_new_key0__addr,
                                          (const unsigned char *)imob_resp_len__addr);
            U8(smartra_send_req) = 0;
            ZS_U16(tmr_smartra_cipher) = 1;
            log_event(0x3B);
            U8(smartra_send_state) = 4;
        } else {
            U8(smartra_cmd) = 4;
            PUTFLAG(1, lv_ans_err_imob);
        }
        return;
    }
    /* learning: count a fast key while allowed */
    if (imob_data_ram_state_imob == 2 && key_state_imob == 2 && !FLAG(lv_key_fast_imob) && U8(imob_learn_act) == 0 &&
        TST(lv_fmy_imob, 9) && imob_data_ram_ctr_key_fast_imob < 0x20) {
        PUTFLAG(1, lv_key_fast_imob);
        imob_data_ram_ctr_key_fast_imob++;
    }
    U8(smartra_cmd) = 6;
}

void _near SMARTRA_Send_Frame(void)
{
    if (U8(smartra_send_req) <= 7 || !RX)
        return;
    FRAME = 0x0A;
    CODE = 0x41;
    U8(smartra_tx_len) = U8(imob_resp_len);
    U8(smartra_tx_seed) = U8(imob_resp_seed);
    U8(smartra_tx_sdr0) = U8(imob_resp_b0);
    U8(smartra_tx_sdr1) = U8(imob_resp_b1);
    U8(smartra_tx_sdr2) = U8(imob_tx_src0);
    U8(smartra_tx_c0) = U8(imob_tx_src1);
    U8(smartra_tx_c1) = U8(imob_tx_src2);
    U8(smartra_tx_c2) = U8(imob_tx_src3);
    SMARTRA_flush_RX_buffers();
    U8(smartra_send_state) = 5;
}

void _near SMARTRA_rt_VerifyResp(void)
{
    if (!RX || U8(smartra_send_req) < 0x0C)
        return;
    if (FRAME != 5) {
        unexpected();
        return;
    }
    if ((U8(imob_rx0) ^ CODE) == 0x0E && (U8(imob_rx1) ^ U8(smartra_tx_len)) == U8(q_imob_resp_key) &&
        (U8(imob_rx2) ^ U8(smartra_tx_seed)) == U8(imob_mac0) &&
        (U8(imob_rx3) ^ U8(smartra_tx_sdr0)) == U8(imob_mac1)) {
        U8(smartra_cmd) = 3;
    } else {
        PUTFLAG(1, lv_ans_err_imob);
        U8(smartra_cmd) = 4;
    }
}

void _near SMARTRA_rt_SetCmdFail(void)
{
    U8(smartra_cmd) = 4;
}

void SMARTRA_runtime_auth_sm(void)
{
    switch (U8(smartra_send_state)) {
    case 1: Imob_Handle_FrameR(); break;
    case 2: Imob_CheckKeySignature(); break;
    case 3: Imob_ValidateKey(); break;
    case 4: SMARTRA_Send_Frame(); break;
    case 5: SMARTRA_rt_VerifyResp(); break;
    default: SMARTRA_rt_SetCmdFail(); break;
    }
}
