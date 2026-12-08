/*
 * Ending and resetting the bootloader's KWP session: 82H StopCommunication,
 * 20H StopDiagnosticSession, the receive buffers' reset and the one by
 * session state, and the K-line baud rate's setting.
 *
 * kwp_comms_flags bit 13: the session's request done (20H/82H toggle on it,
 * as 11H does); bit 12: a response pending. The P3 limit (0E54CH, FFEEH:
 * none), the timing thresholds (0E65EH, 0E65FH), the session's type index
 * (0E65CH). The communication objects 0-2 are the CAN channels' mailboxes.
 *
 * All far. 82H calls KWP_Init_ProgrammingSession, which reads R12-R15 on
 * entry as tools/callers.py traces them (indirect calls further on): the
 * code before that call doesn't touch them. The only read of R5 after the
 * baud setting is the MUL R5,R0 in the erased bytes of KWP_Session_Tick,
 * whose product nothing uses.
 *
 * KWP_BL_SID_20_StopDiagSession_progB stays in assembly: in the application
 * it calls through page 0's pointers (rt_callfar_via_r5r4), which C can't
 * without the application's ___c166_icall.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void KWP_BL_SID_82_StopCommunication(void) __asm__("KWP_BL_SID_82_STOPCOMMUNICATION");
void KWP_BL_SID_20_StopDiagnosticSession(void) __asm__("KWP_BL_SID_20_STOPDIAGNOSTICSESSION");
void KWP_Rx_Buffers_Reset(void) __asm__("KWP_RX_BUFFERS_RESET");
void KWP_RxBuf_Reset_BySession(void) __asm__("?KWP_HELPER_DB92");
void BL_Kline_SetBaudrate(unsigned ch, unsigned lo, unsigned hi) __asm__("BL_KLINE_SETBAUDRATE");

/* elsewhere in the bootloader */
void KWP_Init_ProgrammingSession(void) __asm__("KWP_INIT_PROGRAMMINGSESSION");
void BL_EnterProgrammingSession(void) __asm__("BL_ENTERPROGRAMMINGSESSION");
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
void CommObj_ClearPendingFlagByHandle(unsigned h) __asm__("COMMOBJ_CLEARPENDINGFLAGBYHANDLE");
void KWP_RxBuf_Reset_ClrFd04(void) __asm__("KWP_RXBUF_RESET_CLRFD04");
void KWP_RxBuf_Reset_ClrFd02(void) __asm__("KWP_RXBUF_RESET_CLRFD02");
unsigned BL_Kline_CalcBaudrateReload(unsigned lo, unsigned hi) __asm__("BL_KLINE_CALCBAUDRATERELOAD");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define P3_LIMIT     W(0xE54CU)
#define THR_A        B(0xE65EU)
#define THR_B        B(0xE65FU)
#define SESSION_IDX  B(0xE65CU)
#define SESSION      B(0xE660U)
#define RXBUF        0xE559U
#define CHANNELS (*(const unsigned char _huge *)((unsigned long)W(0xE53EU) << 14 | (W(0xE53CU) & 0x3FFFU)))

/* first call: answered (bit 13 set); the next ends the session */
void KWP_BL_SID_82_StopCommunication(void)
{
    if (!_getbit(kwp_comms_flags, 13)) {
        _putbit(1, kwp_comms_flags, 13);
        B(kwp_nrc__addr) = 0;
        return;
    }
    B(0xE784U) = 0;                     /* bl_flash_driver_ready */
    KWP_Init_ProgrammingSession();
    BL_EnterProgrammingSession();
    _putbit(0, kwp_comms_flags, 13);
}

/* first call: the default session (no P3 limit), answered; the next leaves it */
void KWP_BL_SID_20_StopDiagnosticSession(void)
{
    if (_getbit(kwp_comms_flags, 13)) {
        _putbit(0, kwp_comms_flags, 12);
        THR_A = 0;
        _putbit(0, kwp_comms_flags, 13);
        return;
    }
    P3_LIMIT = 0xFFEE;
    THR_B = 0;
    SESSION_IDX = 0;
    KWP_SecAccess_GrantFromFlashFlags();
    _putbit(1, kwp_comms_flags, 13);
    B(kwp_nrc__addr) = 0;
}

void KWP_Rx_Buffers_Reset(void)
{
    W(kwp_req_ptr__addr) = RXBUF;
    W(kwp_buf_base__addr) = RXBUF;
    W(kwp_buf_limit__addr) = 0xFF;
    W(0xE788U) = 0;                     /* kwp_req_arg0, kwp_req_arg1 */
    W(0xE78AU) = 0;
    kwp_prog_flags = 0;
    CommObj_ClearPendingFlagByHandle(0);
    CommObj_ClearPendingFlagByHandle(1);
    CommObj_ClearPendingFlagByHandle(2);
}

/* the reset for the session's state: none 0, K-line (bit 2) and/or CAN (bit 1) */
void KWP_RxBuf_Reset_BySession(void)
{
    if (SESSION == 0) {
        KWP_RxBuf_Reset_ClrFd04();
        return;
    }
    if (SESSION & 4)
        KWP_RxBuf_Reset_ClrFd02();
    if (SESSION & 2)
        KWP_RxBuf_Reset_ClrFd04();
}

/* S0BG from the rate (lo, hi) for a channel below the table's count */
void BL_Kline_SetBaudrate(unsigned ch, unsigned lo, unsigned hi)
{
    if (ch < CHANNELS)
        S0BG = BL_Kline_CalcBaudrateReload(lo, hi);
}
