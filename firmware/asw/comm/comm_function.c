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
#include "cal.h"

void KWP_App_SubFunction_Dispatcher(void) __asm__("KWP_APP_SUBFUNCTION_DISPATCHER");
void KWP_SID31_StartRoutineByLocalId(void) __asm__("KWP_SID31_STARTROUTINEBYLOCALID");
void _near KWP_App_SubFn_0_case(unsigned char id) __asm__("KWP_APP_SUBFN_0_CASE");
void _near KWP_App_SubFn_1_case(unsigned char id) __asm__("KWP_APP_SUBFN_1_CASE");
void _near KWP_App_SubFn_4_case(unsigned char id) __asm__("KWP_APP_SUBFN_4_CASE");
void _near KWP_App_SubFn_6_case(unsigned char id) __asm__("KWP_APP_SUBFN_6_CASE");
void _near KWP_App_SubFn_7_case(unsigned char id) __asm__("KWP_APP_SUBFN_7_CASE");
void _near KWP_App_SubFn_8_case(unsigned char id) __asm__("KWP_APP_SUBFN_8_CASE");
void _near KWP_App_SubFn_reject_NRC12(void) __asm__("KWP_APP_SUBFN_REJECT_NRC12");
void _near ClrBits_kwp_comms_flags_a80(void) __asm__("CLRBITS_KWP_COMMS_FLAGS_A80");
void _near KWP_App_SID_reject_NRC11(void) __asm__("KWP_APP_SID_REJECT_NRC11");
#define ARM(n) void _near KWP_App_SID_##n##_case(unsigned char *p) __asm__("KWP_APP_SID_" #n "_CASE");
ARM(12) ARM(13) ARM(14) ARM(15) ARM(16) ARM(17) ARM(18) ARM(19)
ARM(1A) ARM(1B) ARM(1C) ARM(1D) ARM(1E) ARM(20) ARM(21)

unsigned char Calc_Inh_IV_AS(unsigned char lid) __asm__("CALC_INH_IV_AS");
unsigned KWP_App_IOControl_By_LocalId(unsigned char lid, unsigned char *out) __asm__("KWP_APP_IOCONTROL_BY_LOCALID");
unsigned char KWP_io_adaptive_values_adjustment(unsigned char lid) __asm__("KWP_IO_ADAPTIVE_VALUES_ADJUSTMENT");
unsigned char KWP_App_Handler_0e4644(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E4644");
unsigned char KWP_App_Handler_0e46bc(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E46BC");
unsigned char KWP_App_Handler_0e4d00(unsigned id, const unsigned char *d) __asm__("KWP_APP_HANDLER_0E4D00");
void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");
void Imob_Update_WarnLamp(unsigned code) __asm__("IMOB_UPDATE_WARNLAMP");
void SMARTRA_disable(void) __asm__("SMARTRA_DISABLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define REQ ((unsigned char *)ZS_U16(kwp_req_ptr))
#define LEN U16(kwp_msg_len)
#define NRC U8(kwp_nrc)
#define STATE U8(imob_data_ram_state_imob)
#define TQ_MID ((unsigned char *)0xF64EU)

/* ---- the sub-function dispatcher ---- */

void _near KWP_App_SubFn_0_case(unsigned char id)
{
    NRC = LEN == 3 ? Calc_Inh_IV_AS(id) : 0x79;
}

void _near KWP_App_SubFn_1_case(unsigned char id)
{
    unsigned r = KWP_App_IOControl_By_LocalId(id, REQ);

    NRC = (unsigned char)(r >> 8);
    LEN = NRC == 0 ? (r & 0xFF) + 3 : 3;
}

void _near KWP_App_SubFn_4_case(unsigned char id)
{
    NRC = LEN == 3 ? KWP_io_adaptive_values_adjustment(id) : 0x79;
}

void _near KWP_App_SubFn_6_case(unsigned char id)
{
    NRC = KWP_App_Handler_0e4644(id, REQ);
}

void _near KWP_App_SubFn_7_case(unsigned char id)
{
    NRC = KWP_App_Handler_0e46bc(id, REQ);
}

void _near KWP_App_SubFn_8_case(unsigned char id)
{
    NRC = KWP_App_Handler_0e4d00(id, REQ);
}

void _near KWP_App_SubFn_reject_NRC12(void)
{
    NRC = 0x12;
}

void KWP_App_SubFunction_Dispatcher(void)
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
        _putbit(0, lv_fmy_imob, 5);
    Imob_DTC_update_comms();
}

void _near ClrBits_kwp_comms_flags_a80(void)
{
    _putbit(0, kwp_comms_flags, 15);
}

void _near KWP_App_SID_reject_NRC11(void)
{
    _putbit(0, kwp_comms_flags, 15);
    tail();
}

void KWP_SID31_StartRoutineByLocalId(void)
{
    unsigned char *p = REQ;

    _putbit(1, kwp_comms_flags, 15);
    if (!TST(bl_mode_status_flags, 4)) {
        ClrBits_kwp_comms_flags_a80();
        return;
    }
    switch ((unsigned char)(*p++ - 0x12)) {
    case 0x00: KWP_App_SID_12_case(p); break;
    case 0x01: KWP_App_SID_13_case(p); break;
    case 0x02: KWP_App_SID_14_case(p); break;
    case 0x03: KWP_App_SID_15_case(p); break;
    case 0x04: KWP_App_SID_16_case(p); break;
    case 0x05: KWP_App_SID_17_case(p); break;
    case 0x06: KWP_App_SID_18_case(p); break;
    case 0x07: KWP_App_SID_19_case(p); break;
    case 0x08: KWP_App_SID_1A_case(p); break;
    case 0x09: KWP_App_SID_1B_case(p); break;
    case 0x0A: KWP_App_SID_1C_case(p); break;
    case 0x0B: KWP_App_SID_1D_case(p); break;
    case 0x0C: KWP_App_SID_1E_case(p); break;
    case 0x0E: KWP_App_SID_20_case(p); break;
    case 0x0F: KWP_App_SID_21_case(p); break;
    default:
        KWP_App_SID_reject_NRC11();
        return;
    }
    tail();
}

/* the length wrong: the request's format error */
static void bad_len(void)
{
    _putbit(1, lv_fmy_imob, 5);
    NRC = 0x10;
}

/* the lock: the immobiliser locked out for c_dly_lock_imob minutes */
static void lock(void)
{
    STATE = 4;
    U8(lv_crank_c289) = U8(imob_sdr_ctr);
    U8(imob_sdr_ctr) = 4;
    Imob_Update_WarnLamp(c_dly_lock_imob * 60U + 2);
    U16(imob_ca40) = c_dly_lock_imob * 60U;
}

/* the answer to a request byte 2 (0F0H), else the request refused */
static void answer(unsigned char *p)
{
    if (p[0] == 2) {
        p[0] = 0xF0;
        LEN = 3;
        NRC = 0;
    } else {
        NRC = 0x10;
    }
}

/* ---- the immobiliser's status ---- */

void _near KWP_App_SID_12_case(unsigned char *p)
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

void _near KWP_App_SID_13_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = 0x10;
        return;
    }
    p[0] = U8(imob_sdr_ctr);
    LEN = 3;
    NRC = 0;
}

void _near KWP_App_SID_14_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = 0x10;
        return;
    }
    p[0] = STATE;
    LEN = 3;
    NRC = 0;
}

void _near KWP_App_SID_15_case(unsigned char *p)
{
    if (LEN != 2) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || (STATE != 1 && STATE != 4)) {
        NRC = 0x10;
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

void _near KWP_App_SID_16_case(unsigned char *p)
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
    NRC = 0x10;
    _putbit(0, lv_fmy_imob, 2);
}

void _near KWP_App_SID_17_case(unsigned char *p)
{
    if (LEN != 4) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE != 1) {
        NRC = 0x10;
        return;
    }
    U16(lv_crank_c162) = (unsigned)p[0] << 8 | p[1];
    NRC = 0;
}

void _near KWP_App_SID_18_case(unsigned char *p)
{
    unsigned v;

    if (LEN != 4) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE != 1) {
        NRC = 0x10;
        return;
    }
    v = (unsigned)p[0] << 8 | p[1];
    U16(inj_cc_0) = v;
    if (U8(ctr_imob_nvm_2) < 3 && v == U16(imob_sdr_b5)) {
        _putbit(1, lv_carb_err, 15);
        if (TST(lv_fmy_imob, 2)) {
            _putbit(1, lv_fmy_imob, 1);
            U8(imob_data_ram_ctr_lih_imob)++;
            _putbit(0, lv_fmy_imob, 7);
            U16(imob_ca42) = c_dly_lih_imob;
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
    NRC = 0x10;
    U8(diag_c283) = 0;
}

void _near KWP_App_SID_19_case(unsigned char *p)
{
    if (LEN != 3) {
        bad_len();
        return;
    }
    if (U8(n_32) == 0 && (TST(lv_carb_err, 15) || TST(imob_bw, 10) || U8(imob_sdr_ctr) == 2)) {
        if (p[0] == 1) {
            U16(imob_sdr_b5) = U16(lv_crank_c162);
            U8(imob_sdr_ctr) = 1;
            p[0] = 1;
            LEN = 3;
            NRC = 0;
        } else {
            answer(p);
        }
    } else {
        NRC = 0x10;
    }
    _putbit(0, lv_carb_err, 15);
    _putbit(0, imob_bw, 10);
}

/* ---- the SMARTRA seed ---- */

#define SEED ((unsigned char *)q_imob_seed_material__addr)   /* 0CA1EH: 9 bytes, to imob_ca26 */

void _near KWP_App_SID_1A_case(unsigned char *p)
{
    unsigned char i;

    if (LEN != 0x0B) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0) {
        NRC = 0x10;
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
        NRC = 0x10;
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
    NRC = 0x10;
}

/* ---- the key learning, keys 1-4 (k 0-3) ---- */

static void queue_3c(void)
{
    TQ_MID[U8(tq_mid_wr)] = 0x3C;
    U8(tq_mid_wr) = (U8(tq_mid_wr) + 1) & 0x1F;
    if (U8(tq_mid_wr) == U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        U8(tq_mid_rd) = (U8(tq_mid_rd) + 1) & 0x1F;
    }
}

static void learn(unsigned char *p, unsigned char k)
{
    _Bool busy;
    unsigned char done;

    if (!TST(imob_bw, 10)) {
        NRC = 0x10;
        U8(imob_ca2a) = 0;
        return;
    }
    _putbit(0, imob_bw, 10);
    busy = TST(kwp_comms_flags, 11);
    if (LEN != 3 && !busy) {
        bad_len();
        U8(imob_ca2a) = 0;
        return;
    }
    if (U8(n_32) != 0 ||
        (k == 0 ? (STATE != 1 && STATE != 2 && STATE != 3)
                : (STATE != 1 || U8(imob_data_ctl_key_nr_learn_imob) != k))) {
        NRC = 0x10;
        U8(imob_ca2a) = 0;
        return;
    }
    if (p[0] != 1 && !busy) {
        answer(p);
        U8(imob_ca2a) = 0;
        return;
    }
    if (!busy) {
        /* the SMARTRA write started */
        if (k != 3)
            U8(imob_ca2a) = 1;
        U8(imob_key_wr_idx) = k;
        if (k == 0)
            SMARTRA_disable();
        U8(smartra_proto_step) = 1;
        NRC = 0x78;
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
            U8(imob_ca2a) = 1;
        _putbit(1, imob_bw, 10);
        break;
    default:
        NRC = 0x10;
        break;
    }
    U8(imob_key_wr_done) = 0;
}

void _near KWP_App_SID_1B_case(unsigned char *p)
{
    learn(p, 0);
}

void _near KWP_App_SID_1C_case(unsigned char *p)
{
    learn(p, 1);
}

void _near KWP_App_SID_1D_case(unsigned char *p)
{
    learn(p, 2);
}

void _near KWP_App_SID_1E_case(unsigned char *p)
{
    learn(p, 3);
}

/* ---- the reset ---- */

void _near KWP_App_SID_20_case(unsigned char *p)
{
    unsigned char i;

    if (LEN != 3) {
        bad_len();
        return;
    }
    if (U8(n_32) != 0 || STATE == 2 || !TST(imob_bw, 10)) {
        NRC = 0x10;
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
        NRC = 0x10;
    }
}

void _near KWP_App_SID_21_case(unsigned char *p)
{
    (void)p;
    if (LEN != 2) {
        bad_len();
        return;
    }
    LEN = 2;
    NRC = 0;
}
