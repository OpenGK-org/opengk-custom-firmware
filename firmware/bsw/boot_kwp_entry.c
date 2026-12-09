/*
 * The bootloader's KWP session entries: 10H StartDiagnosticSession (comms
 * table A), the tester-present dispatch, a channel's status class, the
 * receive channels' reset, entering the standard and the programming
 * session, and the response's flush.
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
#include "zone_syms.h"

void KWP_BL_SID_10_StartDiagnosticSession(void) __asm__("KWP_BL_SID_10_STARTDIAGNOSTICSESSION");
void KWP_Dispatch_TesterPresentProg(void) __asm__("KWP_DISPATCH_TESTERPRESENTPROG");
unsigned char KWP_CommObj_GetStatusClass(unsigned h) __asm__("KWP_COMMOBJ_GETSTATUSCLASS");
void KWP_Comm_ResetRxChannels(unsigned ch) __asm__("KWP_COMM_RESETRXCHANNELS");
void KWP_Enter_StandardSession(unsigned ch) __asm__("KWP_ENTER_STANDARDSESSION");
void KWP_Enter_ProgrammingSession(unsigned h) __asm__("KWP_ENTER_PROGRAMMINGSESSION");
void KWP_Response_Flush(unsigned close, unsigned r13) __asm__("KWP_RESPONSE_FLUSH");

/* elsewhere in the bootloader */
void BL_EnterProgrammingSession(void) __asm__("BL_ENTERPROGRAMMINGSESSION");
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
void BL_Flash_ClearDriverReady(void) __asm__("BL_FLASH_CLEARDRIVERREADY");
void CommObj_ReadMailboxStatus(unsigned h, unsigned char *out) __asm__("COMMOBJ_READMAILBOXSTATUS");
void CommObj_ClearPendingFlagByHandle(unsigned h) __asm__("COMMOBJ_CLEARPENDINGFLAGBYHANDLE");
void CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
void CommObj_Tp_SubmitSegment(unsigned h, unsigned buf, unsigned lenp, unsigned limit)
    __asm__("COMMOBJ_TP_SUBMITSEGMENT");
void CommObj_Tp_SetTxData(unsigned h, unsigned buf, unsigned limit) __asm__("COMMOBJ_TP_SETTXDATA");
void KWP_Init_ProgrammingSession(void) __asm__("KWP_INIT_PROGRAMMINGSESSION");
void KWP_ServiceTable_Dispatch(unsigned off, unsigned page, unsigned a0, unsigned a1)
    __asm__("KWP_SERVICETABLE_DISPATCH");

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
#define TIMER     W(0xE54AU)            /* kwp_timing_counter */
#define P3        W(0xE54CU)
#define SID_BYTE  B(0xE558U)
#define SUBFN     B(0xE559U)
#define SESSION_IDX B(0xE65CU)
#define THR_A     B(0xE65EU)
#define THR_B     B(0xE65FU)
#define STATE     B(0xE660U)            /* kwp_session_state */
#define REC_FMT   B(0xE662U)
#define ARG0      W(0xE788U)
#define ARG1      W(0xE78AU)
#define HANDLE_RX B(0xE78EU)
#define HANDLE_TX B(0xE78FU)
#define RXBUF     0xE559U

#define COMMS(n)      _getbit(kwp_comms_flags, n)
#define SET_COMMS(n)  _putbit(1, kwp_comms_flags, n)
#define CLR_COMMS(n)  _putbit(0, kwp_comms_flags, n)
#define PROG(n)       _getbit(kwp_prog_flags, n)
#define SET_PROG(n)   _putbit(1, kwp_prog_flags, n)
#define CLR_PROG(n)   _putbit(0, kwp_prog_flags, n)

static unsigned char pbyte(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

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
        NRC = 0x79;
        return;
    }
    NRC = 0x22;
    for (i = 0; i < HB(0x00604UL); i++) {
        if (pbyte(HW(0x0060AUL), HW(0x00608UL) + i) != *REQ)
            continue;
        NRC = 0;
        SESSION_IDX = i;
        if (*REQ == 0x81) {
            P3 = 0xFFEE;
            THR_B = 0;
        } else if (*REQ == 0x85) {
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
void KWP_Dispatch_TesterPresentProg(void)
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
        KWP_Enter_ProgrammingSession(2);
    }
}

unsigned char KWP_CommObj_GetStatusClass(unsigned h)
{
    unsigned char st[4];

    if (IN_BOOT)
        CommObj_ReadMailboxStatus((unsigned char)h, st);
    else
        ((fn2)FN(0xA0428UL))((unsigned char)h, (unsigned)st);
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
            ((fn1)FN(0xA0438UL))(((fn2c)FN(0xA0418UL))(h, 0));
    } else {
        CommObj_ClearPendingFlagByHandle(0);
        CommObj_ClearPendingFlagByHandle(1);
        CommObj_ClearPendingFlagByHandle(2);
    }
}

void KWP_Enter_StandardSession(unsigned ch)
{
    (void)ch;
    session_init();
    if (!(STATE & 2) || COMMS(11) || COMMS(13) || PROG(14))
        return;
    SET_PROG(14);
    if (IN_BOOT)
        CommObj_SetPendingByHandle(2);
    else
        ((fn3)FN(0xA041CUL))(1, 0, 0);
    CLR_COMMS(8);
    CLR_PROG(12);
    if (timed_out())
        SET_PROG(12);
}

void KWP_Enter_ProgrammingSession(unsigned h)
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
        KWP_Init_ProgrammingSession();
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
            ((fn4)FN(0xA0430UL))((unsigned char)h, 0, kwp_msg_len__addr, BUF_LIMIT);
            ((fn3)FN(0xA041CUL))(0, 0, 0);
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
        W(0xFD04U) = 0;                 /* kwp_prog_flags */
        W(0xFD00U) = 0;                 /* kwp_comms_flags */
    }
    SET_COMMS(9);
    TIMER = 0;
    if (IN_BOOT)
        CommObj_Tp_SetTxData(HANDLE_TX, 0xE558U, BUF_LIMIT);
    else
        ((fn3)FN(0xA043CUL))(HANDLE_TX, 0xE558U, BUF_LIMIT);
    if (COMMS(11) && (unsigned char)close == 0)
        return;
    CLR_PROG(9);
    if (P3 >= 0xFFEE)
        STATE = 0;
    else
        SET_COMMS(8);
    if (IN_BOOT) {
        if (!IN_BOOT)
            ((fn0)FN(0xA0420UL))();
        CommObj_ClearPendingFlagByHandle(0);
        CommObj_ClearPendingFlagByHandle(2);
        if (!IN_BOOT)
            ((fn0)FN(0xA0424UL))();
    } else
        ((fn3)FN(0xA041CUL))(2, 0, 0);
}
