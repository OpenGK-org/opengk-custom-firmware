/*
 * The bootloader's KWP session entries: 10H StartDiagnosticSession (comms
 * table A), the tester-present dispatch, a channel's status class, the
 * receive channels' reset, the channels' callbacks KWP_OnRxFirstFrame
 * (its second slot: see docs/firmware/findings.md K9) and
 * KWP_OnRequestReceived (a request is complete: its SID taken, the timer
 * restarted, kwp_prog_flags bits 9/13 set; the session reset to the
 * default only when P2/P3 ran out), and the response's flush.
 *
 * kwp_session_state (0E660H): 0 none, bit 1 a session (2 standard); the
 * receive buffer at 0E559H (its SID byte at 0E558H), 0FFH long. The
 * timing: kwp_timing_counter (0E54AH) against the P2 threshold (0E65FH) and
 * P3 (0E54CH, 0FFEEH: none). kwp_comms_flags (0FD00H): bit 8 the P3 timer
 * runs, 9 the counter restarted, 11 a response under way, 12/13 the timing
 * (SID 83H) and, here, a session change pending; kwp_prog_flags (0FD04H):
 * 7 programming entered, 9 a request under way, 10, 11, 12 a time-out, 13,
 * 14 the standard session's request.
 *
 * The communication objects are the bootloader's (bl_mode_status_flags bit
 * 5) or the application's, through its pointer table (0A0418H on: an
 * indirect far call; the asm read it through DPP1 at 4418H). Those calls
 * get what the asm set; the registers it left are their own callers'.
 *
 * GetStatusClass: the mailbox status (1-10) to a class, as page 0's jump
 * table at 03F8H did (now 0: the C has its own switch): 7 -> 1, 2, 4, 5 ->
 * 3, 9 and others -> 0, the rest 2. All far; callers read RL4 after
 * GetStatusClass, nothing after the others.
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

void KWP_BL_SID_10_StartDiagnosticSession(void) __asm__("KWP_BL_SID_10_STARTDIAGNOSTICSESSION");
void KWP_Disp_Rx_Func_Done_Ch2(void) __asm__("KWP_DISP_RX_FUNC_DONE_CH2");
unsigned char KWP_CommObj_GetStatusClass(unsigned h) __asm__("KWP_COMMOBJ_GETSTATUSCLASS");

typedef void (*fn0)(void);
typedef unsigned char (*fn2c)(unsigned, unsigned);
typedef void (*fn1)(unsigned);
typedef void (*fn2)(unsigned, unsigned);
typedef void (*fn3)(unsigned, unsigned, unsigned);
typedef void (*fn4)(unsigned, unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define HW(lin) (*(const unsigned _huge *)(lin))
#define HB(lin) (*(const unsigned char _huge *)(lin))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define NRC       B(kwp_nrc__addr)
#define TIMER     W(kwp_timing_counter__addr)
#define P3        W(kwp_session_p3_timeout__addr)
#define SID_BYTE  B(bl_kwp_sid__addr)
#define SUBFN     B(bl_kwp_subfn__addr)
#define SESSION_IDX B(kwp_session_type_idx__addr)
#define THR_A     B(kwp_timing_thr_a__addr)
#define THR_B     B(kwp_timing_thr_b__addr)
#define STATE     B(kwp_session_state__addr)
#define REC_FMT   B(kwp_req_sid__addr)
#define ARG0      W(kwp_req_arg0__addr)
#define ARG1      W(kwp_req_arg1__addr)
#define HANDLE_RX B(0xE78EU)
#define HANDLE_TX B(kwp_commobj_handle_tx__addr)
#define RXBUF     0xE559U

#define COMMS(n)      _getbit(kwp_comms_flags, n)
#define SET_COMMS(n)  _putbit(1, kwp_comms_flags, n)
#define CLR_COMMS(n)  _putbit(0, kwp_comms_flags, n)
#define PROG(n)       _getbit(kwp_prog_flags, n)
#define SET_PROG(n)   _putbit(1, kwp_prog_flags, n)
#define CLR_PROG(n)   _putbit(0, kwp_prog_flags, n)

static void rx_buffer(void)
{
    W(kwp_req_ptr__addr) = RXBUF;
    BUF_BASE = RXBUF;
    BUF_LIMIT = 0xFF;
}

/* the session's set-up when none runs */
static void session_init(void)
{
    if (STATE == 0) {
        STATE = 2;
        rx_buffer();
        THR_A = 0;
        THR_B = 0;
        P3 = 0xFFEE;
        KWP_SecAccess_GrantFromFlashFlags();
        BL_Flash_ClearDriverReady();
    }
}

/* the counter before the P2 threshold or past P3 */
static int timed_out(void)
{
    return (unsigned)(TIMER + 1) < THR_B || (unsigned)(P3 + 1) < TIMER;
}

/* the session type in the request (page 0's list at 608H, 604H entries) */
void KWP_BL_SID_10_StartDiagnosticSession(void)
{
    unsigned char i;

    if (COMMS(13)) {                    /* the response went out: the change applies */
        CLR_COMMS(12);
        THR_A = 0;
        CLR_COMMS(13);
        return;
    }
    if (MSG_LEN != 2) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    for (i = 0; i < HB(0x00604UL); i++) {
        if (page_byte(HW(0x0060AUL), HW(0x00608UL) + i) != *REQ)
            continue;
        NRC = 0;
        SESSION_IDX = i;
        if (*REQ == KWP_SESSION_0x81_DEFAULT) {
            P3 = 0xFFEE;
            THR_B = 0;
        } else if (*REQ == KWP_SESSION_0x85_FLASH_REPROGRAMMING) {
            P3 = 60000;
            THR_B = 0;
            BL_EnterProgrammingSession();
        } else {
            P3 = 5000;
            THR_B = 0;
        }
        KWP_SecAccess_GrantFromFlashFlags();
        SET_COMMS(13);
        return;
    }
}

/* a tester present (3E 80) in the standard session keeps it; anything else
   enters the programming session on channel 2 */
void KWP_Disp_Rx_Func_Done_Ch2(void)
{
    unsigned char kept = 0;

    if (PROG(14) || PROG(9) || COMMS(11))
        kept = 1;
    else if (STATE == 0 || (STATE & 2)) {
        CommObj_Tp_SubmitSegment(2, (unsigned)REQ - 1, kwp_msg_len__addr, BUF_LIMIT);
        if (MSG_LEN == 2 && SID_BYTE == 0x3E && SUBFN == 0x80) {
            kept = 1;
            SET_COMMS(9);
            TIMER = 0;
        }
    }
    if (kept == 0) {
        HANDLE_TX = 0;
        SET_PROG(7);
        KWP_OnRequestReceived(2);
    }
}

unsigned char KWP_CommObj_GetStatusClass(unsigned h)
{
    unsigned char st[4];

    if (IN_BOOT)
        CommObj_ReadMailboxStatus((unsigned char)h, st);
    else
        ((fn2)FN(app_if_mbx_status__addr))((unsigned char)h, (unsigned)st);
    switch (st[2]) {
    case 7:
        return 1;
    case 2: case 4: case 5:
        return 3;
    case 1: case 3: case 6: case 8: case 10:
        return 2;
    default:
        return 0;
    }
}

/* the session closed unless a request runs on a busy channel (class 3) */
void KWP_Comm_ResetRxChannels(unsigned ch)
{
    unsigned char cls = KWP_CommObj_GetStatusClass((unsigned char)ch);
    unsigned h;

    if (STATE != 0 && STATE != 2)
        return;
    if (PROG(9) && cls == 3)
        return;
    CLR_COMMS(13);
    CLR_COMMS(11);
    CLR_PROG(10);
    CLR_PROG(9);
    CLR_PROG(13);
    CLR_PROG(11);
    SET_COMMS(9);
    rx_buffer();
    if (P3 >= 0xFFEE) {
        STATE = 0;
        CLR_COMMS(8);
    } else
        SET_COMMS(8);
    if (!IN_BOOT) {
        for (h = 0; h < 3; h++)
            ((fn1)FN(app_if_clear_pending__addr))(((fn2c)FN(app_if_commobj_handle__addr))(h, 0));
    } else {
        CommObj_ClearPendingFlagByHandle(0);
        CommObj_ClearPendingFlagByHandle(1);
        CommObj_ClearPendingFlagByHandle(2);
    }
}

void KWP_OnRxFirstFrame(unsigned ch)
{
    (void)ch;
    session_init();
    if (!(STATE & 2) || COMMS(11) || COMMS(13) || PROG(14))
        return;
    SET_PROG(14);
    if (IN_BOOT)
        CommObj_SetPendingByHandle(2);
    else
        ((fn3)FN(app_if_kwp_set_pending__addr))(1, 0, 0);
    CLR_COMMS(8);
    CLR_PROG(12);
    if (timed_out())
        SET_PROG(12);
}

void KWP_OnRequestReceived(unsigned h)
{
    unsigned char was7 = 0;

    session_init();
    if (!(STATE & 2) || COMMS(11) || COMMS(13))
        return;
    if (!PROG(14) && timed_out())
        SET_PROG(12);
    else
        CLR_PROG(14);
    if (PROG(12)) {
        if (PROG(7))
            was7 = 1;
        KWP_Session_ResetToDefault();
        if (was7)
            SET_PROG(7);
        THR_A = 0;
        THR_B = 0;
        P3 = 0xFFEE;
        STATE = 2;
    }
    HANDLE_RX = (unsigned char)h;
    if (!PROG(7)) {
        if (IN_BOOT) {
            CommObj_Tp_SubmitSegment((unsigned char)h, 0, kwp_msg_len__addr, BUF_LIMIT);
            CommObj_SetPendingByHandle(0);
            CommObj_SetPendingByHandle(2);
        } else {
            ((fn4)FN(app_if_tp_submit_segment__addr))((unsigned char)h, 0, kwp_msg_len__addr, BUF_LIMIT);
            ((fn3)FN(app_if_kwp_set_pending__addr))(0, 0, 0);
        }
    }
    REC_FMT = REQ[-1];
    SET_COMMS(9);
    TIMER = 0;
    CLR_COMMS(8);
    SET_PROG(13);
    SET_PROG(9);
}

/* the response out; close (low byte) ends the session's flags too */
void KWP_Response_Flush(unsigned close, unsigned r13)
{
    (void)r13;
    rx_buffer();
    if ((unsigned char)close == 0) {
        CLR_PROG(10);
        SID_BYTE = REC_FMT & 0xBF;
        if (COMMS(13)) {
            KWP_ServiceTable_Dispatch(0x0604, 0, ARG0, ARG1);
            CLR_COMMS(13);
        }
    } else {
        W(kwp_prog_flags__addr) = 0;
        W(kwp_comms_flags__addr) = 0;
    }
    SET_COMMS(9);
    TIMER = 0;
    if (IN_BOOT)
        CommObj_Tp_SetTxData(HANDLE_TX, 0xE558U, BUF_LIMIT);
    else
        ((fn3)FN(app_if_tp_set_tx_data__addr))(HANDLE_TX, 0xE558U, BUF_LIMIT);
    if (COMMS(11) && (unsigned char)close == 0)
        return;
    CLR_PROG(9);
    if (P3 >= 0xFFEE)
        STATE = 0;
    else
        SET_COMMS(8);
    if (IN_BOOT) {
        if (!IN_BOOT)
            ((fn0)FN(app_if_kwp_hook_pre__addr))();
        CommObj_ClearPendingFlagByHandle(0);
        CommObj_ClearPendingFlagByHandle(2);
        if (!IN_BOOT)
            ((fn0)FN(app_if_kwp_hook_post__addr))();
    } else
        ((fn3)FN(app_if_kwp_set_pending__addr))(2, 0, 0);
}
