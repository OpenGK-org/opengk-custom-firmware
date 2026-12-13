/*
 * The KWP application services: the sub-function dispatcher (the request's
 * local id and sub-function 0-8: the inhibit and adaptation services, the
 * I/O control and the routine handlers; 2, 3, 5 and above 8 NRC 12H) and
 * the start-routine dispatcher (SID 31H with the routine 12H-21H: the
 * immobiliser's services, only in bootloader mode bit 4; 1FH and others
 * NRC 11H), whose arms answer in the request buffer after the routine
 * byte and end in the shared tail (lv_fmy_imob bit 5 cleared on success,
 * the immobiliser's DTC update). The immobiliser services: its status
 * (12H-15H), the SMARTRA seed exchange and its check (1AH), the key
 * learning of keys 1-4 (1BH-1EH: the SMARTRA write started, then polled
 * through imob_key_wr_done, an event 3CH queued while it runs), the
 * PIN-code check and its counters (16H-19H), the reset (20H), 21H.
 *
 * Both dispatchers are far entries of the KWP SID tables; they become a
 * switch, and the arms, whose offsets the tables at 0A2126H and 0A2138H
 * still list, near functions taking the request pointer (R9). Replaces
 * comm_function.a66, imob_comms.a66, imob_sdr.a66 and comm_kwp.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "cal.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/imob/imob.h"
#include "asw/ti/ti.h"
#include "bits.h"
#include "evlog.h"

void KWP_SID30_IOControlByLocalId(void) __asm__("KWP_SID30_IOCONTROLBYLOCALID");
void KWP_SID31_StartRoutineByLocalId(void) __asm__("KWP_SID31_STARTROUTINEBYLOCALID");
void _near KWP_App_SubFn_0_case(unsigned char id) __asm__("KWP_APP_SUBFN_0_CASE");
void _near KWP_App_SubFn_1_case(unsigned char id) __asm__("KWP_APP_SUBFN_1_CASE");
void _near KWP_App_SubFn_4_case(unsigned char id) __asm__("KWP_APP_SUBFN_4_CASE");
void _near KWP_App_SubFn_6_case(unsigned char id) __asm__("KWP_APP_SUBFN_6_CASE");
void _near KWP_App_SubFn_7_case(unsigned char id) __asm__("KWP_APP_SUBFN_7_CASE");
void _near KWP_App_SubFn_8_case(unsigned char id) __asm__("KWP_APP_SUBFN_8_CASE");
void _near KWP_App_SubFn_reject_NRC12(void) __asm__("KWP_APP_SUBFN_REJECT_NRC12");
void _near ClrBits_kwp_comms_flags(void) __asm__("CLRBITS_KWP_COMMS_FLAGS");
void _near KWP_App_SID_reject_NRC11(void) __asm__("KWP_APP_SID_REJECT_NRC11");
#define ARM(n) void _near KWP_App_Routine_##n##_case(unsigned char *p) __asm__("KWP_APP_ROUTINE_" #n "_CASE");
ARM(12) ARM(13) ARM(14) ARM(15) ARM(16) ARM(17) ARM(18) ARM(19)
ARM(1A) ARM(1B) ARM(1C) ARM(1D) ARM(1E) ARM(20) ARM(21)

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define REQ ((unsigned char *)ZS_U16(kwp_req_ptr))
#define LEN U16(kwp_msg_len)
#define NRC U8(kwp_nrc)
#define STATE U8(imob_data_ram_state_imob)

/* ---- the sub-function dispatcher ---- */

void _near KWP_App_SubFn_0_case(unsigned char id)
{
    NRC = LEN == 3 ? KWP_IO_Return_Control(id) : KWP_NRC_0x79_WRONG_LENGTH;
}

void _near KWP_App_SubFn_1_case(unsigned char id)
{
    unsigned r = KWP_IO_Report_State(id, REQ);

    NRC = (unsigned char)(r >> 8);
    LEN = NRC == 0 ? (r & 0xFF) + 3 : 3;
}

void _near KWP_App_SubFn_4_case(unsigned char id)
{
    NRC = LEN == 3 ? KWP_IO_Reset_Adaptives(id) : KWP_NRC_0x79_WRONG_LENGTH;
}

void _near KWP_App_SubFn_6_case(unsigned char id)
{
    NRC = KWP_IO_Execute_Option(id, REQ);
}

void _near KWP_App_SubFn_7_case(unsigned char id)
{
    NRC = KWP_IO_Short_Term_Adj(id, REQ);
}

void _near KWP_App_SubFn_8_case(unsigned char id)
{
    NRC = KWP_IO_Long_Term_Adj(id, REQ);
}

void _near KWP_App_SubFn_reject_NRC12(void)
{
    NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
}

void KWP_SID30_IOControlByLocalId(void)
{
    unsigned char id = REQ[0], sub = REQ[1];

    U16(kwp_req_ptr) += 2;
    switch (sub) {
    case 0: KWP_App_SubFn_0_case(id); break;
    case 1: KWP_App_SubFn_1_case(id); break;
    case 4: KWP_App_SubFn_4_case(id); break;
    case 6: KWP_App_SubFn_6_case(id); break;
    case 7: KWP_App_SubFn_7_case(id); break;
    case 8: KWP_App_SubFn_8_case(id); break;
    default: KWP_App_SubFn_reject_NRC12(); break;
    }
    U16(kwp_req_ptr) = U16(kwp_buf_base);
}

/* ---- the start-routine dispatcher ---- */

static void tail(void)
{
    if (NRC == 0)
        PUTFLAG(0, lv_tester_err_imob);
    Imob_DTC_update_comms();
}

void _near ClrBits_kwp_comms_flags(void)
{
    _putbit(0, kwp_comms_flags, 15);
}

void _near KWP_App_SID_reject_NRC11(void)
{
    _putbit(0, kwp_comms_flags, 15);
    tail();
}

#define FIRST_ROUTINE KWP_ROUTINE_0x12_IMMO_STATUS_1

void KWP_SID31_StartRoutineByLocalId(void)
{
    unsigned char *p = REQ;

    _putbit(1, kwp_comms_flags, 15);
    if (!FLAG(bl_imob_inactive)) {
        ClrBits_kwp_comms_flags();
        return;
    }
    switch ((unsigned char)(*p++ - FIRST_ROUTINE)) {      /* as the assembly: the routine less 12H */
    case KWP_ROUTINE_0x12_IMMO_STATUS_1 - FIRST_ROUTINE: KWP_App_Routine_12_case(p); break;
    case KWP_ROUTINE_0x13_IMMO_STATUS_2 - FIRST_ROUTINE: KWP_App_Routine_13_case(p); break;
    case KWP_ROUTINE_0x14_IMMO_STATUS_3 - FIRST_ROUTINE: KWP_App_Routine_14_case(p); break;
    case KWP_ROUTINE_0x15_IMMO_STATUS_4 - FIRST_ROUTINE: KWP_App_Routine_15_case(p); break;
    case KWP_ROUTINE_0x16_IMMO_PIN_1 - FIRST_ROUTINE: KWP_App_Routine_16_case(p); break;
    case KWP_ROUTINE_0x17_IMMO_PIN_2 - FIRST_ROUTINE: KWP_App_Routine_17_case(p); break;
    case KWP_ROUTINE_0x18_IMMO_PIN_3 - FIRST_ROUTINE: KWP_App_Routine_18_case(p); break;
    case KWP_ROUTINE_0x19_IMMO_PIN_4 - FIRST_ROUTINE: KWP_App_Routine_19_case(p); break;
    case KWP_ROUTINE_0x1A_IMMO_SEED - FIRST_ROUTINE: KWP_App_Routine_1A_case(p); break;
    case KWP_ROUTINE_0x1B_IMMO_LEARN_KEY_1 - FIRST_ROUTINE: KWP_App_Routine_1B_case(p); break;
    case KWP_ROUTINE_0x1C_IMMO_LEARN_KEY_2 - FIRST_ROUTINE: KWP_App_Routine_1C_case(p); break;
    case KWP_ROUTINE_0x1D_IMMO_LEARN_KEY_3 - FIRST_ROUTINE: KWP_App_Routine_1D_case(p); break;
    case KWP_ROUTINE_0x1E_IMMO_LEARN_KEY_4 - FIRST_ROUTINE: KWP_App_Routine_1E_case(p); break;
    case KWP_ROUTINE_0x20_IMMO_RESET - FIRST_ROUTINE: KWP_App_Routine_20_case(p); break;
    case KWP_ROUTINE_0x21_IMMO_UNKNOWN - FIRST_ROUTINE: KWP_App_Routine_21_case(p); break;
    default:
        KWP_App_SID_reject_NRC11();
        return;
    }
    tail();
}

/* the length wrong: the request's format error */
static void bad_len(void)
{
    PUTFLAG(1, lv_tester_err_imob);
    NRC = KWP_NRC_0x10_GENERAL_REJECT;
}

/* the lock: the immobiliser locked out for c_dly_lock_imob minutes */
static void lock(void)
{
    STATE = 4;
    U8(imob_sdr_ctr_save) = U8(imob_sdr_ctr);
    U8(imob_sdr_ctr) = 4;
    Imob_Update_WarnLamp(c_dly_lock_imob * 60U + 2);
    U16(ctr_dly_lock_imob) = c_dly_lock_imob * 60U;
}

/* the answer to a request byte 2 (0F0H), else the request refused */
static void answer(unsigned char *p)
{
    if (p[0] == 2) {
        p[0] = 0xF0;
        LEN = 3;
        NRC = 0;
    } else {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
    }
}

/* ---- the immobiliser's status ---- */

void _near KWP_App_Routine_12_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    p[0] = U8(imob_data_ctl_key_nr_learn_imob);
    p[1] = STATE;
    p[2] = U8(key_state_imob);
    LEN = 5;
    NRC = 0;
}

void _near KWP_App_Routine_13_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    p[0] = U8(imob_sdr_ctr);
    LEN = 3;
    NRC = 0;
}

void _near KWP_App_Routine_14_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    p[0] = STATE;
    LEN = 3;
    NRC = 0;
}

void _near KWP_App_Routine_15_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || (STATE != 1 && STATE != 4)) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    if (STATE == 4) {
        p[0] = 4;
        LEN = 3;
    } else {
        LEN = 2;
    }
    NRC = 0;
}

/* ---- the PIN code ---- */

void _near KWP_App_Routine_16_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) == 0 && (U8(imob_sdr_ctr) == 1 || U8(imob_sdr_ctr) == 4) &&
        U8(imob_data_ram_ctr_lih_imob) < c_ctr_lih_imob) {
        if (STATE == 1) {
            _putbit(1, lv_fmy_imob, 2);
            LEN = 2;
            NRC = 0;
            return;
        }
        if (STATE == 4) {
            _putbit(0, lv_fmy_imob, 2);
            p[0] = 4;
            LEN = 3;
            NRC = 0;
            return;
        }
    }
    NRC = KWP_NRC_0x10_GENERAL_REJECT;
    _putbit(0, lv_fmy_imob, 2);
}

void _near KWP_App_Routine_17_case(unsigned char *p)
{
    if (LEN != 4) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE != 1) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    U16(pin_new_kwp_imob) = (unsigned)p[0] << 8 | p[1];
    NRC = 0;
}

void _near KWP_App_Routine_18_case(unsigned char *p)
{
    unsigned v;

    if (LEN != 4) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE != 1) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    v = (unsigned)p[0] << 8 | p[1];
    U16(pin_kwp_imob) = v;
    if (U8(ctr_imob_nvm_2) < 3 && v == U16(imob_sdr_b5)) {
        _putbit(1, lv_carb_err, 15);
        if (TST(lv_fmy_imob, 2)) {
            PUTFLAG(1, lv_lih_imob);
            U8(imob_data_ram_ctr_lih_imob)++;
            _putbit(0, lv_fmy_imob, 7);
            U16(ctr_dly_lih_imob) = c_dly_lih_imob;
            Imob_Update_WarnLamp(c_dly_lih_imob / 5U + 2);
        }
        U8(ctr_imob_nvm_2) = 0;
        p[0] = 1;
        LEN = 3;
        NRC = 0;
        return;
    }
    _putbit(0, lv_carb_err, 15);
    if (U8(imob_sdr_ctr) == 1) {
        if (U8(ctr_imob_nvm_2) >= 2)
            lock();
        if (U8(ctr_imob_nvm_2) < 0xFF)
            U8(ctr_imob_nvm_2)++;
    }
    NRC = KWP_NRC_0x10_GENERAL_REJECT;
    U8(state_lih_imob) = 0;
}

void _near KWP_App_Routine_19_case(unsigned char *p)
{
    if (LEN != 3) {
        bad_len();
        return;
    }
    if (U8(n_32) == 0 && (TST(lv_carb_err, 15) || TST(imob_bw, 10) || U8(imob_sdr_ctr) == 2)) {
        if (p[0] == 1) {
            U16(imob_sdr_b5) = U16(pin_new_kwp_imob);
            U8(imob_sdr_ctr) = 1;
            p[0] = 1;
            LEN = 3;
            NRC = 0;
        } else {
            answer(p);
        }
    } else {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
    }
    _putbit(0, lv_carb_err, 15);
    _putbit(0, imob_bw, 10);
}

/* ---- the SMARTRA seed ---- */

#define SEED ((unsigned char *)q_imob_seed_material__addr)   /* 0CA1EH: 9 bytes, to imob_mac1 (0CA26H) */

void _near KWP_App_Routine_1A_case(unsigned char *p)
{
    unsigned char i;

    if (LEN != 0x0B) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    if (STATE == 2 || STATE == 3) {
        for (i = 0; i < 9; i++)
            SEED[i] = p[i];
        NRC = 0;
        _putbit(1, imob_bw, 10);
        return;
    }
    if (STATE != 1) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    for (i = 0; i < 9; i++)
        if (p[i] != SEED[i])
            break;
    if (i == 9 && U8(ctr_imob_nvm_1) < 3) {
        _putbit(1, imob_bw, 10);
        U8(ctr_imob_nvm_1) = 0;
        REQ[1] = 1;
        LEN = 3;
        NRC = 0;
        return;
    }
    _putbit(0, imob_bw, 10);
    if (U8(ctr_imob_nvm_1) >= 2)
        lock();
    if (U8(ctr_imob_nvm_1) < 0xFF)
        U8(ctr_imob_nvm_1)++;
    NRC = KWP_NRC_0x10_GENERAL_REJECT;
}

/* ---- the key learning, keys 1-4 (k 0-3) ---- */

static void queue_3c(void)
{
    evlog_mid(0x3C);
}

static void learn(unsigned char *p, unsigned char k)
{
    _Bool busy;
    unsigned char done;

    if (!TST(imob_bw, 10)) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        U8(imob_learn_act) = 0;
        return;
    }
    _putbit(0, imob_bw, 10);
    busy = TST(kwp_comms_flags, 11);
    if (LEN != 3 && !busy) {
        bad_len();
        U8(imob_learn_act) = 0;
        return;
    }
    if (U8(n_32) != 0 ||
        (k == 0 ? (STATE != 1 && STATE != 2 && STATE != 3)
                : (STATE != 1 || U8(imob_data_ctl_key_nr_learn_imob) != k))) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        U8(imob_learn_act) = 0;
        return;
    }
    if (p[0] != 1 && !busy) {
        answer(p);
        U8(imob_learn_act) = 0;
        return;
    }
    if (!busy) {
        /* the SMARTRA write started */
        if (k != 3)
            U8(imob_learn_act) = 1;
        U8(imob_key_wr_idx) = k;
        if (k == 0)
            SMARTRA_disable();
        U8(smartra_proto_step) = 1;
        NRC = KWP_NRC_0x78_RESPONSE_PENDING;
        _putbit(1, kwp_comms_flags, 11);
        U16(kwp_buf_base) += LEN;
        _putbit(1, imob_bw, 10);
        return;
    }
    done = U8(imob_key_wr_done);
    if (done == 0) {
        queue_3c();
        _putbit(1, kwp_comms_flags, 10);
        _putbit(1, imob_bw, 10);
        return;
    }
    _putbit(0, kwp_comms_flags, 11);
    switch (done) {
    case 1:
        U8(key_state_imob) = 1;
        _putbit(0, lv_fmy_imob, 0);
        if (k == 0) {
            if (U8(imob_sdr_ctr) == 5)
                U8(imob_sdr_ctr) = 2;
            U8(imob_data_ctl_key_nr_learn_imob) = 1;
            STATE = 1;
        } else {
            U8(imob_data_ctl_key_nr_learn_imob) = k + 1;
        }
        U8(smartra_cmd) = 0;
        LEN = 2;
        NRC = 0;
        if (k != 3)
            _putbit(1, imob_bw, 10);
        break;
    case 4:
        NRC = 0x91;
        break;
    case 3:
        NRC = 0x90;
        if (k == 3)
            U8(imob_learn_act) = 1;
        _putbit(1, imob_bw, 10);
        break;
    default:
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        break;
    }
    U8(imob_key_wr_done) = 0;
}

void _near KWP_App_Routine_1B_case(unsigned char *p)
{
    learn(p, 0);
}

void _near KWP_App_Routine_1C_case(unsigned char *p)
{
    learn(p, 1);
}

void _near KWP_App_Routine_1D_case(unsigned char *p)
{
    learn(p, 2);
}

void _near KWP_App_Routine_1E_case(unsigned char *p)
{
    learn(p, 3);
}

/* ---- the reset ---- */

void _near KWP_App_Routine_20_case(unsigned char *p)
{
    unsigned char i;

    if (LEN != 3) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE == 2 || !TST(imob_bw, 10)) {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
        return;
    }
    _putbit(0, imob_bw, 10);
    if (p[0] == 1) {
        for (i = 0; i < 9; i++)
            SEED[i] = 0;
        SMARTRA_disable();
        U16(imob_sdr_b5) = 0;
        U8(imob_sdr_ctr) = 5;
        STATE = 3;
        U8(smartra_proto_step) = 9;
        U8(key_state_imob) = 0;
        p[0] = 1;
        NRC = 0;
    } else if (p[0] == 2) {
        p[0] = 0xF0;
        NRC = 0;
    } else {
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
    }
}

void _near KWP_App_Routine_21_case(unsigned char *p)
{
    (void)p;
    if (LEN != 2) {
        bad_len();
        return;
    }
    LEN = 2;
    NRC = 0;
}
