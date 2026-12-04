/*
 * Immobilizer (SMARTRA): the teach/learn protocol, one step per call by
 * smartra_proto_step: 1 the presence query (06h), 2 the seed frame (57h),
 * 3 the key request (4Bh), 4 the key against the learnt ones (a match ends
 * it, else the challenge), 5 the challenge frame (41h), 6 the response's
 * check, 7 the key written into the table and the DTCs cleared, 8 the
 * negative response's code to its DTC, 9 idle. A communication error
 * (smartra_comms_status bits 13-15, the response error bit) ends the
 * protocol; after three attempts it sets the DTC at 0D522H. While the
 * activation delay (imob_resp_ready) is out, ans_err_com_imob is 2.
 *
 * The assembly was imob_fmy.a66's dispatcher, jumping through the table at
 * 4928H (data_0xa0500.a66) into arms in imob_smartra_2.a66 and
 * imob_smartra_3.a66 that ended in imob_smartra_3.a66's tail L_BD656,
 * which popped the R6 it pushed; that kept the three in assembly. Here
 * the dispatcher is a switch over near arms; the table still holds their
 * offsets (L_BD656's too, an empty near function now), so they stay at
 * imob_fmy.a66's place in the layout. Called from the task table (far);
 * nothing reads registers afterwards. Replaces imob_fmy.a66,
 * imob_smartra_2.a66 and imob_smartra_3.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void SMARTRA_auth_protocol_sm(void) __asm__("SMARTRA_AUTH_PROTOCOL_SM");
void _near SMARTRA_auth_step1_Init_arm(void) __asm__("SMARTRA_AUTH_STEP1_INIT_ARM");
void _near Imob_BuildResponse(void) __asm__("IMOB_BUILDRESPONSE");
void _near SMARTRA_proto_SendFrame3(void) __asm__("SMARTRA_PROTO_SENDFRAME3");
void _near Imob_ValidateKey_Fmy(void) __asm__("IMOB_VALIDATEKEY_FMY");
void _near SMARTRA_proto_SendFrame5(void) __asm__("SMARTRA_PROTO_SENDFRAME5");
void _near SMARTRA_auth_step6_VerifyResp_arm(void) __asm__("SMARTRA_AUTH_STEP6_VERIFYRESP_ARM");
void _near SMARTRA_auth_step7_WriteKey_arm(void) __asm__("SMARTRA_AUTH_STEP7_WRITEKEY_ARM");
void _near Imob_CommErr_DTC_V2(void) __asm__("IMOB_COMMERR_DTC_V2");
void _near L_BD656(void) __asm__("L_BD656");
void SMARTRA_flush_RX_buffers(void) __asm__("SMARTRA_FLUSH_RX_BUFFERS");
void SMARTRA_load_response_compare(const unsigned char *key, const unsigned char *id,
                                   const unsigned char *chal) __asm__("SMARTRA_LOAD_RESPONSE_COMPARE");
unsigned long SMARTRA_gen_challenge_lcg(void) __asm__("SMARTRA_GEN_CHALLENGE_LCG");
void SMARTRA_disable(void) __asm__("SMARTRA_DISABLE");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define STEP  U8(smartra_proto_step)
#define FRAME U8(smartra_frame_buf)         /* the frame's type: 05h positive */
#define CODE  U8(smartra_tx_cmd)            /* its first byte: 15h a NAK */
#define RX    TST(smartra_comms_status, 12) /* a frame received */
#define DONE  U8(imob_key_wr_done)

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
        U16(dtc_st_grp_ecu) &= ~m;
}

#define DTC_A() dtc(0xD4F8, 0x58B6, 0x1000)
#define DTC_B() dtc(0xD506, 0x58CC, 0x2000)
#define DTC_C() dtc(0xD514, 0x58E2, 0x4000)
#define DTC_D() dtc(0xD522, 0x58F8, 0x8000)

static void next(unsigned char step)
{
    SMARTRA_flush_RX_buffers();
    STEP = step;
}

/* a frame that isn't the one expected: a NAK goes to its code, else an error */
static void unexpected(void)
{
    if (CODE == 0x15)
        STEP = 8;
    else
        _putbit(1, lv_err_com_resp_imob, 0);
}

void _near SMARTRA_auth_step1_Init_arm(void)
{
    U8(smartra_cmd) = 0;
    _putbit(0, lv_fmy_imob, 0);
    DONE = 0;
    if (!RX)
        return;
    U8(imob_resp_ready) = c_max_dly_act_imob;
    FRAME = 2;
    CODE = 6;
    next(2);
}

void _near Imob_BuildResponse(void)
{
    key_state_imob = 0;
    if (!RX)
        return;
    if (FRAME != 2 || CODE != 6) {
        unexpected();
        return;
    }
    FRAME = 0x11;
    CODE = 0x57;
    U8(smartra_tx_len) = 1;
    U8(smartra_tx_seed) = U8(q_imob_seed_material);
    U8(smartra_tx_sdr0) = U8(imob_sdr_b0);
    U8(smartra_tx_sdr1) = U8(imob_sdr_b1);
    U8(smartra_tx_sdr2) = U8(imob_sdr_b2);
    U8(smartra_tx_c0) = 2;
    U8(smartra_tx_c1) = 0x20;
    U8(smartra_tx_c2) = 0x18;
    U8(smartra_tx_sdr3) = U8(imob_sdr_b3);
    U8(smartra_tx_sdr4) = U8(imob_sdr_b4);
    U8(smartra_tx_c3) = 3;
    U8(smartra_tx_c4) = 0x0E;
    U8(smartra_tx_respkey) = U8(q_imob_resp_key);
    U8(smartra_tx_mac0) = U8(imob_ca25);
    U8(smartra_tx_mac1) = U8(imob_ca26);
    next(3);
}

void _near SMARTRA_proto_SendFrame3(void)
{
    if (!RX)
        return;
    if (FRAME != 2 && CODE != 0x15) {
        _putbit(1, lv_err_com_resp_imob, 0);
        return;
    }
    FRAME = 2;
    CODE = 0x4B;
    next(4);
}

static void log_event(unsigned char e)
{
    ((unsigned char *)0xF64EU)[U8(tq_mid_wr)] = e;
    U8(tq_mid_wr) = (U8(tq_mid_wr) + 1) & 0x1F;
    if (U8(tq_mid_wr) == U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        U8(tq_mid_rd) = (U8(tq_mid_rd) + 1) & 0x1F;
    }
}

void _near Imob_ValidateKey_Fmy(void)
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
            const unsigned char *k = (const unsigned char *)(0xCA0CU + 4U * i);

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
    SMARTRA_load_response_compare((const unsigned char *)0xCA1E, (const unsigned char *)0xC28B,
                                  (const unsigned char *)0xCA4A);
    U8(smartra_send_req) = 0;
    U16(t_oneshot_sched) = 1;
    log_event(0x3B);
    STEP = 5;
}

void _near SMARTRA_proto_SendFrame5(void)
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
    next(6);
}

void _near SMARTRA_auth_step6_VerifyResp_arm(void)
{
    if (!RX || U8(smartra_send_req) < 0x0C)
        return;
    if (FRAME != 5) {
        unexpected();
        return;
    }
    if ((U8(imob_c2a0) ^ CODE) == 0x0E && (U8(imob_c2a1) ^ U8(smartra_tx_len)) == U8(q_imob_resp_key) &&
        (U8(imob_c2a2) ^ U8(smartra_tx_seed)) == U8(imob_ca25) &&
        (U8(imob_c2a3) ^ U8(smartra_tx_sdr0)) == U8(imob_ca26)) {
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
    k = (unsigned char *)(0xCA0CU + 4U * U8(imob_key_wr_idx));
    k[0] = U8(imob_new_key0);
    k = (unsigned char *)(0xCA0CU + 4U * U8(imob_key_wr_idx));
    k[1] = U8(imob_new_key1);
    k = (unsigned char *)(0xCA0CU + 4U * U8(imob_key_wr_idx));
    k[2] = U8(imob_new_key2);
    k = (unsigned char *)(0xCA0CU + 4U * U8(imob_key_wr_idx));
    k[3] = U8(imob_new_key3);
    U16(key_imob_1) = U16(imob_key_table);
    U16(imob_ca50) = U16(imob_key_tab_c);
    U16(key_imob_2) = U16(imob_ca10);
    U16(imob_ca54) = U16(imob_ca12);
    U16(key_imob_3) = U16(imob_ca14);
    U16(imob_ca58) = U16(imob_ca16);
    U16(key_imob_4) = U16(imob_ca18);
    U16(imob_ca5c) = U16(imob_ca1a);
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

/* the negative response's code (smartra_tx_len) to its DTC */
void _near Imob_CommErr_DTC_V2(void)
{
    unsigned char c;

    U8(ans_err_com_imob) = 3;
    c = U8(smartra_tx_len);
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
void _near L_BD656(void)
{
}

void SMARTRA_auth_protocol_sm(void)
{
    if (TST(smartra_comms_status, 14))
        U8(ans_err_com_imob) = 2;
    if (TST(smartra_comms_status, 13) || TST(smartra_comms_status, 15) || TST(lv_err_com_resp_imob, 0))
        U8(ans_err_com_imob) = 1;
    if (U8(ans_err_com_imob) == 2 || U8(ans_err_com_imob) == 1) {
        STEP = 9;
        DONE = 2;
        if (U8(imob_auth_state) < 3) {
            U8(imob_auth_state)++;
        } else {
            U8(dtc_test_result) = U8(ans_err_com_imob) == 2 || TST(lv_fmy_imob, 11) ? 8 : 2;
            DTC_D();
        }
    }
    switch (STEP) {
    case 1: SMARTRA_auth_step1_Init_arm(); break;
    case 2: Imob_BuildResponse(); break;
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
