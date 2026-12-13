/*
 * The bootloader's KWP glue: the session's reset to the default session
 * (the bootloader's own, or the application's KWP_Session_Reset through
 * 0A0414H), the communication channels' set-up after a session change, the service
 * table's dispatch, a request's processing (the service, its response
 * framed and sent), and a helper that reads the memory request's address.
 *
 * The service table (page:offset, its descriptor: +1 the record count, +2
 * a record's length, +8 page:offset... the records: +0 the handler (far),
 * +4 the SID it serves, +5 its permission data): the record for
 * kwp_req_sid is checked by page 0's permission routine (216H:
 * KWP_Check_ServicePermission, page:offset of the record's +5), and its
 * handler runs when the NRC stays 0. The application's permission gate
 * (0A0410H) runs first for a non-zero argument pair; kwp_comms_flags bit 15
 * skips the table once.
 *
 * The application's pointer table (0A0410H on, the asm read it through
 * DPP1 at 4410H) gives the session set-up (0A0414H) and the channel
 * lookup (0A0418H). All far; callers read nothing it leaves, but
 * ?KWP_Req_Mem_Addr's R4:R5 (no caller).
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

void KWP_Setup_CommChannels(unsigned ch) __asm__("KWP_SETUP_COMMCHANNELS");
unsigned long KWP_Req_Mem_Addr(void) __asm__("?KWP_REQ_MEM_ADDR");
void KWP_Process_Request(unsigned a0, unsigned a1) __asm__("KWP_PROCESS_REQUEST");

typedef void (*fn0)(void);
typedef void (*fn2)(unsigned, unsigned);
typedef unsigned long (*fn2l)(unsigned, unsigned);
typedef void (*fn3)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define NRC       B(kwp_nrc__addr)
#define REQ_SID   B(kwp_req_sid__addr)
#define HANDLE_RX B(0xE78EU)
#define HANDLE_TX B(kwp_commobj_handle_tx__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define BUF_LIMIT W(kwp_buf_limit__addr)
#define TIMER     W(kwp_timing_counter__addr)
#define P3        W(kwp_session_p3_timeout__addr)
#define THR_A     B(kwp_timing_thr_a__addr)
#define STATE     B(kwp_session_state__addr)
#define ARG0      W(kwp_req_arg0__addr)
#define ARG1      W(kwp_req_arg1__addr)
#define RESP_LEN  W(0xE78CU)            /* the response's length to send */
#define COMMS(n)      _getbit(kwp_comms_flags, n)
#define SET_COMMS(n)  _putbit(1, kwp_comms_flags, n)
#define CLR_COMMS(n)  _putbit(0, kwp_comms_flags, n)
#define PROG(n)       _getbit(kwp_prog_flags, n)
#define SET_PROG(n)   _putbit(1, kwp_prog_flags, n)
#define CLR_PROG(n)   _putbit(0, kwp_prog_flags, n)

/* in the bootloader: back to the default session (state reset, P3 5000,
   the security grant, the K-line at the default rate, the bootloader's
   programming state armed); else the application's reset (0A0414H) */
void KWP_Session_ResetToDefault(void)
{
    if (!IN_BOOT) {
        ((fn0)FN(app_if_kwp_session_reset__addr))();
        return;
    }
    _putbit(1, kwp_comms_flags, 9);
    W(kwp_timing_counter__addr) = 0;
    B(kwp_session_state__addr) = 1;
    W(kwp_comms_flags__addr) = 0;
    KWP_SecAccess_GrantFromFlashFlags();
    B(kwp_session_type_idx__addr) = 0;
    B(kwp_e765__addr) = 0;
    B(kwp_timing_thr_a__addr) = 0x19;                  /* the P2 thresholds */
    B(kwp_timing_thr_b__addr) = 0x37;
    W(kwp_session_p3_timeout__addr) = 5000;                  /* P3 */
    W(kwp_req_ptr__addr) = 0xE559U;
    W(kwp_buf_base__addr) = 0xE559U;
    W(kwp_buf_limit__addr) = 0xFF;
    W(kwp_dyndef_len__addr) = 0;
    W(bl_mem_p_unlocked__addr) = 0xE65DU;               /* the memory request: the unlocked bits' and */
    W(bl_mem_p_nrc__addr) = kwp_nrc__addr;         /* the NRC's addresses, 3-byte addresses */
    B(bl_addr_size__addr) = 3;
    BL_EnterProgrammingSession();
    BL_Kline_InitBaud_Default();
    KWP_Rx_Buffers_Reset();
    _putbit(0, kwp_comms_flags, 8);
    B(kwp_session_state__addr) = 0;
}

/* channel 0: the session reset to the default; else the handles the
   application's lookup gives for channels 0-2, then their pending flags */
void KWP_Setup_CommChannels(unsigned ch)
{
    if (ch == 0) {
        KWP_SecAccess_SetPenaltyDelay(0);
        KWP_Session_ResetToDefault();
        return;
    }
    _putbit(0, kwp_comms_flags, 15);
    if ((unsigned long)HANDLE_TX == ((fn2l)FN(app_if_commobj_handle__addr))(0, 0))
        HANDLE_TX = 0;
    if ((unsigned long)HANDLE_RX == ((fn2l)FN(app_if_commobj_handle__addr))(1, 0))
        HANDLE_RX = 1;
    else if ((unsigned long)HANDLE_RX == ((fn2l)FN(app_if_commobj_handle__addr))(2, 0))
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

    NRC = KWP_NRC_0x11_SERVICE_NOT_SUPPORTED;
    if (a0 | a1)
        ((fn2)FN(app_if_kwp_dispatch__addr))(a0, a1);
    if (_getbit(kwp_comms_flags, 15)) {
        _putbit(0, kwp_comms_flags, 15);
        return;
    }
    roff = page_word(page, off + 8);
    rpage = page_word(page, off + 0x0A);
    for (i = 0; i < page_byte(page, off + 1) && !found; i++) {
        if (page_byte(rpage, roff + 4) == REQ_SID) {
            ((fn2)FN(0x00216UL))(roff + 5, rpage);
            if (NRC == 0)
                ((fn0)((unsigned long)page_word(rpage, roff + 2) << 16 | page_word(rpage, roff)))();
            found = 1;
        } else
            roff += page_byte(page, off + 2);
    }
}

/* the memory request's address (0E7CEH, 32 bits) */
unsigned long KWP_Req_Mem_Addr(void)
{
    return (unsigned long)W(bl_mem_addr_hi__addr) << 16 | W(bl_mem_addr__addr);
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
        ((fn3)FN(app_if_tp_set_tx_data__addr))(HANDLE_TX, buf, BUF_LIMIT);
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
            NRC = KWP_NRC_0x10_GENERAL_REJECT;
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
                r[-1] = REQ_SID | KWP_RESPONSE_0x40_POSITIVE;
            } else {
                RESP_LEN = 3;
                r[-1] = KWP_SID_0x7F_NEGATIVE_RESPONSE;
                r[0] = REQ_SID;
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
                        ((fn0)FN(app_if_kwp_hook_pre__addr))();
                    CommObj_ClearPendingFlagByHandle(0);
                    CommObj_ClearPendingFlagByHandle(2);
                    if (!IN_BOOT)
                        ((fn0)FN(app_if_kwp_hook_post__addr))();
                } else
                    ((fn3)FN(app_if_kwp_set_pending__addr))(2, 0, 0);
            }
        }
        CLR_PROG(11);
    }
    if (PROG(15) && !PROG(10) && THR_A <= TIMER) {
        SET_PROG(10);
        if (IN_BOOT)
            CommObj_Tp_Send(HANDLE_TX, RESP_LEN, 0);
        else
            ((fn3)FN(app_if_tp_send__addr))(HANDLE_TX, RESP_LEN, 0);
        CLR_PROG(15);
    }
}
