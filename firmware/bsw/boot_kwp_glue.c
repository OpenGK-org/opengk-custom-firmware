/*
 * The bootloader's KWP glue: the programming session's (re)start, the
 * communication channels' set-up after a session change, the service
 * table's dispatch, a request's processing (the service, its response
 * framed and sent), and a helper that reads the memory request's address.
 *
 * The service table (page:offset, its descriptor: +1 the record count, +2
 * a record's length, +8 page:offset... the records: +0 the handler (far),
 * +4 the record format it serves, +5 its permission data): the record for
 * kwp_record_fmt is checked by page 0's permission routine (216H:
 * KWP_Check_ServicePermission, page:offset of the record's +5), and its
 * handler runs when the NRC stays 0. The application's permission gate
 * (0A0410H) runs first for a non-zero argument pair; kwp_comms_flags bit 15
 * skips the table once.
 *
 * The application's pointer table (0A0410H on, the asm read it through
 * DPP1 at 4410H) gives the session set-up (0A0414H) and the channel
 * lookup (0A0418H). All far; callers read nothing it leaves, but
 * ?KWP_Helper_ed26's R4:R5 (no caller).
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_Init_ProgrammingSession(void) __asm__("KWP_INIT_PROGRAMMINGSESSION");
void KWP_Setup_CommChannels(unsigned ch) __asm__("KWP_SETUP_COMMCHANNELS");
void KWP_ServiceTable_Dispatch(unsigned off, unsigned page, unsigned a0, unsigned a1)
    __asm__("KWP_SERVICETABLE_DISPATCH");
unsigned long KWP_Helper_ed26(void) __asm__("?KWP_HELPER_ED26");
void KWP_Process_Request(unsigned a0, unsigned a1) __asm__("KWP_PROCESS_REQUEST");

/* elsewhere in the bootloader */
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
void KWP_SecAccess_SetPenaltyDelay(unsigned why) __asm__("KWP_SECACCESS_SETPENALTYDELAY");
void BL_EnterProgrammingSession(void) __asm__("BL_ENTERPROGRAMMINGSESSION");
void BL_Kline_InitBaud_Default(void) __asm__("BL_KLINE_INITBAUD_DEFAULT");
void KWP_Rx_Buffers_Reset(void) __asm__("KWP_RX_BUFFERS_RESET");
void CommObj_ClearPendingFlagByHandle(unsigned h) __asm__("COMMOBJ_CLEARPENDINGFLAGBYHANDLE");
void CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
void CommObj_Tp_SetTxData(unsigned h, unsigned buf, unsigned limit) __asm__("COMMOBJ_TP_SETTXDATA");
void CommObj_Tp_Send(unsigned h, unsigned len, unsigned r14) __asm__("COMMOBJ_TP_SEND");

typedef void (*fn0)(void);
typedef void (*fn2)(unsigned, unsigned);
typedef unsigned long (*fn2l)(unsigned, unsigned);
typedef void (*fn3)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define NRC       B(kwp_nrc__addr)
#define REC_FMT   B(0xE662U)
#define HANDLE_RX B(0xE78EU)
#define HANDLE_TX B(0xE78FU)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define TIMER     W(0xE54AU)
#define P3        W(0xE54CU)
#define THR_A     B(0xE65EU)
#define STATE     B(0xE660U)
#define ARG0      W(0xE788U)
#define ARG1      W(0xE78AU)
#define RESP_LEN  W(0xE78CU)            /* the response's length to send */
#define COMMS(n)      _getbit(kwp_comms_flags, n)
#define SET_COMMS(n)  _putbit(1, kwp_comms_flags, n)
#define CLR_COMMS(n)  _putbit(0, kwp_comms_flags, n)
#define PROG(n)       _getbit(kwp_prog_flags, n)
#define SET_PROG(n)   _putbit(1, kwp_prog_flags, n)
#define CLR_PROG(n)   _putbit(0, kwp_prog_flags, n)

static unsigned pw(unsigned page, unsigned off)
{
    return *(const unsigned _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

static unsigned char pb(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

/* in the bootloader: the session's state reset, K-line at the default
   rate, the programming session entered; else the application's set-up */
void KWP_Init_ProgrammingSession(void)
{
    if (!IN_BOOT) {
        ((fn0)FN(0xA0414UL))();
        return;
    }
    _putbit(1, kwp_comms_flags, 9);
    W(0xE54AU) = 0;                     /* kwp_timing_counter */
    B(0xE660U) = 1;                     /* kwp_session_state */
    W(0xFD00U) = 0;                     /* kwp_comms_flags */
    KWP_SecAccess_GrantFromFlashFlags();
    B(0xE65CU) = 0;                     /* kwp_session_type_idx */
    B(0xE765U) = 0;
    B(0xE65EU) = 0x19;                  /* the P2 thresholds */
    B(0xE65FU) = 0x37;
    W(0xE54CU) = 5000;                  /* P3 */
    W(kwp_req_ptr__addr) = 0xE559U;
    W(kwp_buf_base__addr) = 0xE559U;
    W(kwp_buf_limit__addr) = 0xFF;
    W(0xE54EU) = 0;                     /* kwp_dyndef_len */
    W(0xE7D4U) = 0xE65DU;               /* the memory request: the unlocked bits' and */
    W(0xE7D6U) = kwp_nrc__addr;         /* the NRC's addresses, 3-byte addresses */
    B(0xE7D2U) = 3;
    BL_EnterProgrammingSession();
    BL_Kline_InitBaud_Default();
    KWP_Rx_Buffers_Reset();
    _putbit(0, kwp_comms_flags, 8);
    B(0xE660U) = 0;
}

/* channel 0: the programming session again; else the handles the
   application's lookup gives for channels 0-2, then their pending flags */
void KWP_Setup_CommChannels(unsigned ch)
{
    if (ch == 0) {
        KWP_SecAccess_SetPenaltyDelay(0);
        KWP_Init_ProgrammingSession();
        return;
    }
    _putbit(0, kwp_comms_flags, 15);
    if ((unsigned long)HANDLE_TX == ((fn2l)FN(0xA0418UL))(0, 0))
        HANDLE_TX = 0;
    if ((unsigned long)HANDLE_RX == ((fn2l)FN(0xA0418UL))(1, 0))
        HANDLE_RX = 1;
    else if ((unsigned long)HANDLE_RX == ((fn2l)FN(0xA0418UL))(2, 0))
        HANDLE_RX = 2;
    if (_getbit(kwp_comms_flags, 11)) {
        CommObj_SetPendingByHandle(HANDLE_TX);
        CommObj_SetPendingByHandle(2);
    } else {
        CommObj_ClearPendingFlagByHandle(0);
        CommObj_ClearPendingFlagByHandle(1);
        CommObj_ClearPendingFlagByHandle(2);
    }
}

void KWP_ServiceTable_Dispatch(unsigned off, unsigned page, unsigned a0, unsigned a1)
{
    unsigned roff, rpage, i;
    unsigned char found = 0;

    NRC = 0x11;
    if (a0 | a1)
        ((fn2)FN(0xA0410UL))(a0, a1);
    if (_getbit(kwp_comms_flags, 15)) {
        _putbit(0, kwp_comms_flags, 15);
        return;
    }
    roff = pw(page, off + 8);
    rpage = pw(page, off + 0x0A);
    for (i = 0; i < pb(page, off + 1) && !found; i++) {
        if (pb(rpage, roff + 4) == REC_FMT) {
            ((fn2)FN(0x00216UL))(roff + 5, rpage);
            if (NRC == 0)
                ((fn0)((unsigned long)pw(rpage, roff + 2) << 16 | pw(rpage, roff)))();
            found = 1;
        } else
            roff += pb(page, off + 2);
    }
}

/* the memory request's address (0E7CEH, 32 bits) */
unsigned long KWP_Helper_ed26(void)
{
    return (unsigned long)W(0xE7D0U) << 16 | W(0xE7CEU);
}

static void dispatch(void)
{
    KWP_ServiceTable_Dispatch(0x0604, 0, ARG0, ARG1);
}

static void tx_data(unsigned buf)
{
    if (IN_BOOT)
        CommObj_Tp_SetTxData(HANDLE_TX, buf, BUF_LIMIT);
    else
        ((fn3)FN(0xA043CUL))(HANDLE_TX, buf, BUF_LIMIT);
}

/* a request in a session (kwp_prog_flags bit 9: one is under way; 13: it
   is new): the service runs (page 0's table at 604H), its response is
   framed (positive: the SID + 40H; negative: 7FH, the SID, the NRC) and
   handed to the transport, then sent once the P2 minimum (the counter past
   0E65EH) has passed. Bits: prog 10 sent, 11 a response to frame, 15 one
   framed; comms 10 the response pending (78H) or none, 13 a deferred
   change, 11 a response under way. */
void KWP_Process_Request(unsigned a0, unsigned a1)
{
    if (!(STATE & 2))
        return;
    ARG0 = a0;
    ARG1 = a1;
    if (!PROG(9))
        return;
    if (PROG(13)) {
        CLR_PROG(13);
        CLR_PROG(10);
        CLR_COMMS(10);
        CLR_COMMS(13);
        CLR_COMMS(11);
        if (MSG_LEN > BUF_LIMIT)
            NRC = 0x10;
        else {
            W(kwp_req_ptr__addr) = BUF_BASE;
            dispatch();
            if (PROG(7) && (NRC == 0x11 || NRC == 0x12))
                SET_COMMS(10);
        }
        SET_PROG(11);
    } else if (!PROG(15) && !PROG(10)) {
        dispatch();
        SET_PROG(11);
    }
    if (COMMS(10) && COMMS(13) && PROG(11)) {
        dispatch();
        CLR_COMMS(13);
    }
    if (PROG(11)) {
        if (!COMMS(10)) {
            unsigned char *r = (unsigned char *)BUF_BASE;

            if (NRC == 0) {
                RESP_LEN = MSG_LEN;
                r[-1] = REC_FMT | 0x40;
            } else {
                RESP_LEN = 3;
                r[-1] = 0x7F;
                r[0] = REC_FMT;
                r[1] = NRC;
            }
            tx_data(BUF_BASE - 1);
            SET_PROG(15);
        } else {
            CLR_COMMS(10);
            if (!COMMS(11)) {
                tx_data(0xE558U);
                CLR_PROG(9);
                if (P3 >= 0xFFEE && !COMMS(13))
                    STATE = 0;
                else {
                    SET_COMMS(9);
                    SET_COMMS(8);
                }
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
        }
        CLR_PROG(11);
    }
    if (PROG(15) && !PROG(10) && THR_A <= TIMER) {
        SET_PROG(10);
        if (IN_BOOT)
            CommObj_Tp_Send(HANDLE_TX, RESP_LEN, 0);
        else
            ((fn3)FN(0xA0434UL))(HANDLE_TX, RESP_LEN, 0);
        CLR_PROG(15);
    }
}
