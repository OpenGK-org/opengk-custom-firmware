/*
 * Immobilizer (SMARTRA): the teach/learn protocol, one step per call by
 * smartra_proto_step: 1 the presence query (06h), 2 the key written into
 * the transponder (57h: pages 1-3, the password, the key, the configuration
 * 0Eh and the transponder's password), 3 the key's ID (4Bh), 4 the key against the learnt ones (a match ends
 * it, else the challenge), 5 the challenge frame (41h), 6 the response's
 * check, 7 the key written into the table and the DTCs cleared, 8 the
 * negative response's code to its DTC, 9 idle. A communication error
 * (flags_fd5c bits 13-15, the response error bit) ends the
 * protocol; after three attempts it sets the DTC at 0D522H. While the
 * activation delay (imob_resp_ready) is out, ans_err_com_imob is 2.
 *
 * Also the communication-error DTCs and the command that follows an
 * exchange (Imob_Cmd_After_Exchange: retry while the response is pending, else fail with
 * lv_fmy_imob bit 11), the fault memory's reset and DTC update; the event
 * log entry 3Bh with the one-shot scheduler request, while the send
 * request is at most 0Bh; and one cipher byte step (eight clock bits;
 * during send requests 4-7 and 8-11 the bit, smartra_out, inverted in the
 * first range, is shifted into the frame byte at 0C298H + the request,
 * which then counts on). The cipher clock (imob_cipher.c) reads no
 * registers on entry: callers.py's RH2/RH3/RH6 there are byte values
 * combined with word XOR/AND and only their low byte used.
 *
 * Imob_Cmd_Default and Imob_Cmd_After_Exchange were labels inside Imob_CommErr_DTC:
 * imob_smartra.a66 jumped to them (`JMPA`; imob_fail.c calls them), the
 * table at 0A0918H holds Imob_Cmd_After_Exchange's offset and imob_dtc.c calls
 * it; none of them passes anything, so they are functions here. They stay
 * in segment B with imob_smartra.
 *
 * The assembly was imob_fmy.a66's dispatcher, jumping through the table at
 * 4928H (data_0xa0500.a66) into arms in imob_smartra_2.a66 and
 * imob_smartra_3.a66 that ended in imob_smartra_3.a66's tail SMARTRA_auth_step9_Nop,
 * which popped the R6 it pushed; that kept the three in assembly. Here
 * the dispatcher is a switch over near arms; the table still holds their
 * offsets (SMARTRA_auth_step9_Nop's too, an empty near function now), so they stay at
 * imob_fmy.a66's place in the layout. Called from the task table (far);
 * nothing reads registers afterwards, nor after the others
 * (tools/callers.py). Replaces imob_fmy.a66,
 * imob_smartra_2.a66 and imob_smartra_3.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "smartra_ids.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/imob/imob.h"
#include "asw/sys/sys.h"
#include "bits.h"
#include "evlog.h"

void SMARTRA_auth_protocol_sm(void) __asm__("SMARTRA_AUTH_PROTOCOL_SM");
void _near SMARTRA_auth_step1_Init_arm(void) __asm__("SMARTRA_AUTH_STEP1_INIT_ARM");
void _near Imob_Write_Key_Pages(void) __asm__("IMOB_WRITE_KEY_PAGES");
void _near SMARTRA_proto_SendFrame3(void) __asm__("SMARTRA_PROTO_SENDFRAME3");
void _near Imob_ValidateKey_Fmy(void) __asm__("IMOB_VALIDATEKEY_FMY");
void _near SMARTRA_proto_SendFrame5(void) __asm__("SMARTRA_PROTO_SENDFRAME5");
void _near SMARTRA_auth_step6_VerifyResp_arm(void) __asm__("SMARTRA_AUTH_STEP6_VERIFYRESP_ARM");
void _near SMARTRA_auth_step7_WriteKey_arm(void) __asm__("SMARTRA_AUTH_STEP7_WRITEKEY_ARM");
void _near Imob_CommErr_DTC_V2(void) __asm__("IMOB_COMMERR_DTC_V2");
void _near SMARTRA_auth_step9_Nop(void) __asm__("SMARTRA_AUTH_STEP9_NOP");
void Queue_SMARTRA_Cipher_Step(void) __asm__("QUEUE_SMARTRA_CIPHER_STEP");
void SMARTRA_Cipher_Step(void) __asm__("SMARTRA_CIPHER_STEP");

#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define STEP  U8(smartra_proto_step)
#define FRM_LEN U8(smartra_frm_len)       /* the frame's length byte */
#define FRM_D0  U8(smartra_frm_d0)        /* the action sent, or the first byte received */
#define RX    FLAG(smartra_rx_frame) /* a frame received */
#define DONE  U8(imob_key_wr_done)
#define CMD   ZS_U8(smartra_cmd)
#define READY ZS_U8(imob_resp_ready)
#define REQ ZS_U8(smartra_send_req)
#define BYTE (*(unsigned char *)(imob_tx_src0__addr - 4U + REQ))   /* requests 4-11 */

/* after an exchange: the command and the answer error from the status */
void Imob_Cmd_After_Exchange(void)
{
    if (CMD == 0)
        return;
    if (FLAG(lv_err_com_p2max_imob)) {
        if (ans_err_com_imob != 3)
            ans_err_com_imob = 2;
        if (READY > 0)
            CMD = 1;
    }
    if (FLAG(lv_err_com_p1max_imob) || FLAG(lv_err_com_p4max_imob) || FLAG(lv_err_com_resp_imob)) {
        if (ans_err_com_imob != 3)
            ans_err_com_imob = 1;
        if (READY > 0)
            CMD = 1;
    }
    if (READY != 0)
        return;
    if (CMD == 0 || CMD == 3 || CMD == 4 || CMD == 6)
        return;
    PUTFLAG(1, lv_ans_not_imob);
    CMD = 4;
}

/* the DTC with its record and descriptor, its status bit in lv_ecu_err,
   the group bit cleared once it is done */
#define DTC(res, rec, desc, bit, done, grp)                    \
    do {                                                       \
        ZS_U8(dtc_test_result) = (res);                        \
        DTC_Update_Immediate(rec, desc);                       \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, bit);     \
        if (ZS_U8(done) & 0x20)                                \
            ZS_U16(dtc_ncpl_4_) &= (grp);                   \
    } while (0)

void Imob_CommErr_DTC(void)
{
    ans_err_com_imob = 3;
    switch (ZS_U8(smartra_frm_d1)) {                /* a NAK's error code */
    case SMARTRA_NAK_0x01_ANTENNA:
        DTC(1, dtc_rec_imob_b__addr, DTC_DESC(DTC_ID_0x4D_P1691_IMOB_ANTENNA), 13, dtc_done_imob_b, 0xDFFF);
        break;
    case SMARTRA_NAK_0x02_TRANSPONDER:
        DTC(4, dtc_rec_imob_a__addr, DTC_DESC(DTC_ID_0x4C_P1693_IMOB_TRANSPONDER), 12, dtc_done_imob_a, 0xEFFF);
        break;
    case SMARTRA_NAK_0x03_INVALID_REQUEST:
        DTC(4, dtc_rec_imob_c__addr, DTC_DESC(DTC_ID_0x4E_P1694_IMOB_INVALID_REQUEST), 14, dtc_done_imob_c, 0xBFFF);
        break;
    case SMARTRA_NAK_0x04_PASSWORD_MODE:
        DTC(8, dtc_rec_imob_a__addr, DTC_DESC(DTC_ID_0x4C_P1693_IMOB_TRANSPONDER), 12, dtc_done_imob_a, 0xEFFF);
        break;
    case SMARTRA_NAK_0x11_WRITE_PAGE_1: case SMARTRA_NAK_0x12_WRITE_PAGE_2: case SMARTRA_NAK_0x13_WRITE_PAGE_3:
    case SMARTRA_NAK_0x14_WRITE_PAGE_4: case SMARTRA_NAK_0x15_WRITE_PAGE_5: case SMARTRA_NAK_0x16_WRITE_PAGE_6:
    case SMARTRA_NAK_0x17_WRITE_PAGE_7:
        DTC(1, dtc_rec_imob_a__addr, DTC_DESC(DTC_ID_0x4C_P1693_IMOB_TRANSPONDER), 12, dtc_done_imob_a, 0xEFFF);
        break;
    }
    CMD = 1;
    Imob_Cmd_After_Exchange();
}

void Imob_Cmd_Default(void)
{
    CMD = 4;
    Imob_Cmd_After_Exchange();
}

void Reset_lv_fmy_imob(void)
{
    _putbit(0, lv_fmy_imob, 2);
    PUTFLAG(0, lv_lih_imob);
    PUTFLAG(0, lv_ans_pos_imob);
    PUTFLAG(1, lv_lock_imob);
}

void Imob_DTC_Fmy(void)
{
    PUTFLAG(1, lv_not_plaus_data_imob);
    Imob_DTC_update_comms();
}

/* the immobilizer DTCs: record, table entry, lv_ecu_err bit (12-15 for
   records a-d), group bit cleared when done */
static void dtc(unsigned rec, unsigned tab, unsigned m)
{
    DTC_Update_Immediate(rec, tab);
    if (TST(dtc_status_work, 6))
        lv_ecu_err |= m;
    else
        lv_ecu_err &= ~m;
    if (*(volatile unsigned char *)(rec + 10U) & 0x20)
        U16(dtc_ncpl_4_) &= ~m;
}

#define DTC_A() dtc(dtc_rec_imob_a__addr, DTC_DESC(DTC_ID_0x4C_P1693_IMOB_TRANSPONDER), 0x1000)
#define DTC_B() dtc(dtc_rec_imob_b__addr, DTC_DESC(DTC_ID_0x4D_P1691_IMOB_ANTENNA), 0x2000)
#define DTC_C() dtc(dtc_rec_imob_c__addr, DTC_DESC(DTC_ID_0x4E_P1694_IMOB_INVALID_REQUEST), 0x4000)
#define DTC_D() dtc(dtc_rec_imob_d__addr, DTC_DESC(DTC_ID_0x4F_P1690_IMOB_NO_RESPONSE), 0x8000)

static void next(unsigned char step)
{
    SMARTRA_flush_RX_buffers();
    STEP = step;
}

/* a frame that isn't the one expected: a NAK goes to its code, else an error */
static void unexpected(void)
{
    if (FRM_D0 == SMARTRA_ACT_0x15_NAK)
        STEP = 8;
    else
        PUTFLAG(1, lv_err_com_resp_imob);
}

void _near SMARTRA_auth_step1_Init_arm(void)
{
    U8(smartra_cmd) = 0;
    _putbit(0, lv_fmy_imob, 0);
    DONE = 0;
    if (!RX)
        return;
    U8(imob_resp_ready) = c_max_dly_act_imob;
    FRM_LEN = 2;
    FRM_D0 = SMARTRA_ACT_0x06_ACK;
    next(2);
}

void _near Imob_Write_Key_Pages(void)
{
    key_state_imob = 0;
    if (!RX)
        return;
    if (FRM_LEN != 2 || FRM_D0 != SMARTRA_ACT_0x06_ACK) {
        unexpected();
        return;
    }
    FRM_LEN = 0x11;
    FRM_D0 = SMARTRA_ACT_0x57_WRITE_PAGES;
    U8(smartra_frm_d1) = SMARTRA_PAGE_0x01_PASSWORD;
    U8(smartra_frm_d2) = U8(q_imob_seed_material);
    U8(smartra_frm_d3) = U8(imob_sdr_b0);
    U8(smartra_frm_d4) = U8(imob_sdr_b1);
    U8(smartra_frm_d5) = U8(imob_sdr_b2);
    U8(smartra_frm_d6) = SMARTRA_PAGE_0x02_KEY;
    U8(smartra_frm_d7) = 0x20;
    U8(smartra_frm_d8) = 0x18;
    U8(smartra_frm_d9) = U8(imob_sdr_b3);
    U8(smartra_frm_d10) = U8(imob_sdr_b4);
    U8(smartra_frm_d11) = SMARTRA_PAGE_0x03_CONFIG;
    U8(smartra_frm_d12) = 0x0E;                     /* page 3's configuration byte */
    U8(smartra_frm_d13) = U8(q_imob_resp_key);
    U8(smartra_frm_d14) = U8(imob_mac0);
    U8(smartra_frm_d15) = U8(imob_mac1);
    next(3);
}

void _near SMARTRA_proto_SendFrame3(void)
{
    if (!RX)
        return;
    if (FRM_LEN != 2 && FRM_D0 != SMARTRA_ACT_0x15_NAK) {
        PUTFLAG(1, lv_err_com_resp_imob);
        return;
    }
    FRM_LEN = 2;
    FRM_D0 = SMARTRA_ACT_0x4B_IDE;
    next(4);
}

static void log_event(unsigned char e)
{
    evlog_mid(e);
}

void _near Imob_ValidateKey_Fmy(void)
{
    if (!RX)
        return;
    if (FRM_LEN != 5) {
        unexpected();
        return;
    }
    U8(imob_new_key0) = FRM_D0;
    U8(imob_new_key1) = U8(smartra_frm_d1);
    U8(imob_new_key2) = U8(smartra_frm_d2);
    U8(imob_new_key3) = U8(smartra_frm_d3);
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
    if (key_state_imob == 1) {
        DONE = 3;
        STEP = 9;
        return;
    }
    {
        unsigned long ch = SMARTRA_gen_challenge_lcg();

        U16(imob_resp_len) = (unsigned)ch;
        U16(imob_resp_b0) = (unsigned)(ch >> 16);
    }
    SMARTRA_load_response_compare((const unsigned char *)q_imob_seed_material__addr, (const unsigned char *)imob_new_key0__addr,
                                  (const unsigned char *)imob_resp_len__addr);
    U8(smartra_send_req) = 0;
    U16(tmr_smartra_cipher) = 1;
    log_event(0x3B);
    STEP = 5;
}

void _near SMARTRA_proto_SendFrame5(void)
{
    if (U8(smartra_send_req) <= 7 || !RX)
        return;
    FRM_LEN = 0x0A;
    FRM_D0 = SMARTRA_ACT_0x41_AUTHENTICATE;
    U8(smartra_frm_d1) = U8(imob_resp_len);
    U8(smartra_frm_d2) = U8(imob_resp_seed);
    U8(smartra_frm_d3) = U8(imob_resp_b0);
    U8(smartra_frm_d4) = U8(imob_resp_b1);
    U8(smartra_frm_d5) = U8(imob_tx_src0);
    U8(smartra_frm_d6) = U8(imob_tx_src1);
    U8(smartra_frm_d7) = U8(imob_tx_src2);
    U8(smartra_frm_d8) = U8(imob_tx_src3);
    next(6);
}

void _near SMARTRA_auth_step6_VerifyResp_arm(void)
{
    if (!RX || U8(smartra_send_req) < 0x0C)
        return;
    if (FRM_LEN != 5) {
        unexpected();
        return;
    }
    if ((U8(imob_rx0) ^ FRM_D0) == 0x0E && (U8(imob_rx1) ^ U8(smartra_frm_d1)) == U8(q_imob_resp_key) &&
        (U8(imob_rx2) ^ U8(smartra_frm_d2)) == U8(imob_mac0) &&
        (U8(imob_rx3) ^ U8(smartra_frm_d3)) == U8(imob_mac1)) {
        STEP = 7;
    } else {
        DONE = 4;
        STEP = 9;
    }
}

/* the learnt key into its slot, the key words copied, the DTCs cleared */
void _near SMARTRA_auth_step7_WriteKey_arm(void)
{
    unsigned char *k;

    if (U8(imob_key_wr_idx) == 0)
        SMARTRA_disable();
    k = (unsigned char *)(imob_key_table__addr + 4U * U8(imob_key_wr_idx));
    k[0] = U8(imob_new_key0);
    k = (unsigned char *)(imob_key_table__addr + 4U * U8(imob_key_wr_idx));
    k[1] = U8(imob_new_key1);
    k = (unsigned char *)(imob_key_table__addr + 4U * U8(imob_key_wr_idx));
    k[2] = U8(imob_new_key2);
    k = (unsigned char *)(imob_key_table__addr + 4U * U8(imob_key_wr_idx));
    k[3] = U8(imob_new_key3);
    U16(key_imob_1) = U16(imob_key_table);
    U16(key_imob_1_hi) = U16(imob_key_tab_c);
    U16(key_imob_2) = U16(imob_key_tab_2);
    U16(key_imob_2_hi) = U16(imob_key_tab_2_hi);
    U16(key_imob_3) = U16(imob_key_tab_3);
    U16(key_imob_3_hi) = U16(imob_key_tab_3_hi);
    U16(key_imob_4) = U16(imob_key_tab_4);
    U16(key_imob_4_hi) = U16(imob_key_tab_4_hi);
    U8(dtc_test_result) = 0;
    DTC_B();
    DTC_A();
    DTC_C();
    DONE = 1;
    STEP = 9;
    U8(imob_auth_state) = 0;
    U8(dtc_test_result) = 0;
    DTC_D();
}

/* the negative response's code (smartra_frm_d1) to its DTC */
void _near Imob_CommErr_DTC_V2(void)
{
    unsigned char c;

    U8(ans_err_com_imob) = 3;
    c = U8(smartra_frm_d1);
    if (c == 1) {
        U8(dtc_test_result) = 1;
        DTC_B();
        DONE = 2;
    } else if (c == 2 || c == 4 || (c >= 0x11 && c <= 0x17)) {
        U8(dtc_test_result) = c == 2 ? 4 : c == 4 ? 8 : 1;
        DTC_A();
        DONE = 4;
        key_state_imob = 3;
    } else if (c == 3) {
        U8(dtc_test_result) = 4;
        DTC_C();
        DONE = 2;
    } else {
        DONE = 2;
    }
    STEP = 9;
}

/* the table's entry for step 9 (nothing to do) */
void _near SMARTRA_auth_step9_Nop(void)
{
}

void SMARTRA_auth_protocol_sm(void)
{
    if (FLAG(lv_err_com_p2max_imob))
        U8(ans_err_com_imob) = 2;
    if (FLAG(lv_err_com_p1max_imob) || FLAG(lv_err_com_p4max_imob) || FLAG(lv_err_com_resp_imob))
        U8(ans_err_com_imob) = 1;
    if (U8(ans_err_com_imob) == 2 || U8(ans_err_com_imob) == 1) {
        STEP = 9;
        DONE = 2;
        if (U8(imob_auth_state) < 3) {
            U8(imob_auth_state)++;
        } else {
            U8(dtc_test_result) = U8(ans_err_com_imob) == 2 || FLAG(lv_ans_not_imob) ? 8 : 2;
            DTC_D();
        }
    }
    switch (STEP) {
    case 1: SMARTRA_auth_step1_Init_arm(); break;
    case 2: Imob_Write_Key_Pages(); break;
    case 3: SMARTRA_proto_SendFrame3(); break;
    case 4: Imob_ValidateKey_Fmy(); break;
    case 5: SMARTRA_proto_SendFrame5(); break;
    case 6: SMARTRA_auth_step6_VerifyResp_arm(); break;
    case 7: SMARTRA_auth_step7_WriteKey_arm(); break;
    case 8: Imob_CommErr_DTC_V2(); break;
    case 9: break;
    default: STEP = 9; break;
    }
    if (U8(imob_resp_ready) == 0)
        U8(ans_err_com_imob) = 2;
}

void Queue_SMARTRA_Cipher_Step(void)
{
    if (ZS_U8(smartra_send_req) > 0x0B)
        return;
    ZS_U16(tmr_smartra_cipher) = 1;
    evlog_mid(0x3B);
}

void SMARTRA_Cipher_Step(void)
{
    unsigned char i;

    for (i = 0; i < 8; i++) {
        SMARTRA_cipher_clock_bit();
        if (REQ > 3 && REQ < 8) {
            BYTE <<= 1;
            if (ZS_U8(smartra_out) != 1)
                BYTE |= 1;
        }
        if (REQ > 7 && REQ < 12) {
            BYTE <<= 1;
            if (ZS_U8(smartra_out) == 1)
                BYTE |= 1;
        }
    }
    REQ++;
}
