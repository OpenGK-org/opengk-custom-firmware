/*
 * The bootloader's K-line KWP protocol state machine (BL_Kline_KwpProtocol_SM,
 * reached through j_BL_Kline_KwpProtocol_SM): each call takes the channel's
 * status and one received byte, then by bl_kline_proto_state (0E782H):
 *
 *   0     the wake byte 0E0H: the K-line at the session's rate (28A0H
 *         through BL_Sub_8C778), session 1, security from the flash's
 *         flags, the timings' defaults, the request buffer at 0E559H, the
 *         CAN mailboxes 1/2 pending (or the application's hook at 0A041CH)
 *   1     a request's first byte (format: its length in the low 6 bits,
 *         address bytes by the high 2) once the P3 gap has passed, or the
 *         gap's timeout (the receive off, bit 0 restart)
 *   2-5   the target and source address, the length byte, the SID
 *   6     a request's data bytes (an assembly routine: see below)
 *   7     the checksum: session 4, the programming session's 300000 baud
 *   8     the turnaround (thr_a): the receive off, the response's turn
 *   9-15  the response's bytes sent, each once its echo came back (the
 *         status's bit 6 clear and the byte read back the one sent), else
 *         the receive re-armed; 15 the end: the request buffer reset,
 *         a deferred change's dispatch (SID table at 610H)
 *
 * and every call ends checking the request's pointers (past 0E656H: both
 * back to 0E559H, bit 0 restart). Page 0's jump table at 0420H did the
 * dispatch: now 0, the C has a switch.
 *
 * Its K-line calls go to the bootloader's own routines while it runs
 * (bl_mode_status_flags bit 5), else through page 0's pointers 242H-254H;
 * timer: kwp_timing_counter, 0 while kwp_comms_flags bit 9 says the timer
 * restarts. Flag bits as in bsw/boot_kwp_tick.c.
 *
 * State 6 stays in assembly (BL_Kline_ProtoState6, bootloader.a66): the
 * fast TransferData receive (custom/kwp_program_rx.a66, in boot2 at
 * 08F4F8H) is entered by a jump with the state machine's frame (R9 the
 * timer, the byte at [R0]) and leaves by jumps to three of its labels; the
 * shim has that frame and those labels, so the custom code is unchanged.
 *
 * Far; callers read nothing it leaves.
 */
#include <c166.h>
#include "zone_syms.h"

void BL_Kline_KwpProtocol_SM(void) __asm__("BL_KLINE_KWPPROTOCOL_SM");

/* elsewhere in the bootloader */
void BL_Kline_ProtoState6(unsigned t, unsigned b) __asm__("BL_KLINE_PROTOSTATE6");
unsigned long q_BL_Kline_GetChannelStatus(unsigned ch) __asm__("Q_BL_KLINE_GETCHANNELSTATUS");
void q_BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("Q_BL_KLINE_RXBYTE_TOBUF");
unsigned long BL_Sub_8C778(unsigned, unsigned, unsigned) __asm__("BL_SUB_8C778");
unsigned long BL_Kline_SetBaudrate_Wrapper(unsigned, unsigned, unsigned) __asm__("BL_KLINE_SETBAUDRATE_WRAPPER");
void BL_Kline_SetRxErrIrqEnables(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXERRIRQENABLES");
void BL_Kline_SendByte_Blocking(unsigned b) __asm__("BL_KLINE_SENDBYTE_BLOCKING");
void BL_Kline_Comm_Rearm(void) __asm__("BL_KLINE_COMM_REARM");
void KWP_Set_TimingCounter_22(void) __asm__("KWP_SET_TIMINGCOUNTER_22");
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
unsigned char CommObj_SetPendingByHandle(unsigned h) __asm__("COMMOBJ_SETPENDINGBYHANDLE");
void KWP_ServiceTable_Dispatch(unsigned off, unsigned page, unsigned a0, unsigned a1)
    __asm__("KWP_SERVICETABLE_DISPATCH");

typedef unsigned long (*fn1l)(unsigned);
typedef void (*fn2)(unsigned, unsigned);
typedef unsigned long (*fn3l)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)
#define KC(n) _getbit(kwp_comms_flags, n)
#define PC(n) _getbit(bl_prog_comm_flags, n)

#define BUF_LIMIT W(0xE546U)
#define MSG_LEN   W(0xE548U)
#define TIMER     W(0xE54AU)            /* kwp_timing_counter */
#define P3_TIMEOUT W(0xE54CU)
#define REQ       W(0xE550U)            /* kwp_req_ptr */
#define BUF_BASE  W(0xE552U)
#define SID       B(0xE558U)            /* bl_kwp_sid */
#define TYPE_IDX  B(0xE65CU)
#define THR_A     B(0xE65EU)
#define THR_B     B(0xE65FU)
#define SESSION   B(0xE660U)
#define REC_FMT   B(0xE662U)            /* kwp_record_fmt */
#define E765      B(0xE765U)
#define PCI       B(0xE76AU)
#define RST_PREV  B(0xE76BU)
#define RST       B(0xE76CU)
#define LEN_EXT   B(0xE76DU)
#define TICK_A0   W(0xE76EU)
#define TICK_A1   W(0xE770U)
#define RELOAD_LO W(0xE772U)
#define RELOAD_HI W(0xE774U)
#define COPY_PTR  W(0xE77CU)
#define REQ_RD    B(0xE77EU)
#define REQ_WR    B(0xE77FU)            /* the request's checksum */
#define PHASE     B(0xE780U)            /* the bytes left */
#define PROG_LEN  B(0xE781U)
#define STATE     B(0xE782U)
#define SUBST     B(0xE783U)            /* the byte sent last */
#define DRV_READY B(0xE784U)
#define PROG_FMT  B(0xE786U)
#define REQ_BUF   0xE559U
#define REQ_END   0xE657U

static unsigned long baud(unsigned lo, unsigned hi)
{
    if (IN_BOOT)
        return BL_Sub_8C778(0, lo, hi);
    return ((fn3l)FN(0x0024AUL))(0, lo, hi);
}

static void set_baud(unsigned long r)
{
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, (unsigned)r, (unsigned)(r >> 16));
    else
        ((fn3l)FN(0x0024EUL))(0, (unsigned)r, (unsigned)(r >> 16));
}

static void rx_off(void)
{
    if (IN_BOOT)
        BL_Kline_SetRxErrIrqEnables(0, 0);
    else
        ((fn2)FN(0x00252UL))(0, 0);
}

static void restart(void)
{
    _putbit(1, kwp_comms_flags, 9);
    TIMER = 0;
}

/* a response's byte: sent once the previous one's echo came back */
static int echoed(unsigned st, unsigned char b)
{
    if ((st & 0x40) || b != SUBST) {
        BL_Kline_Comm_Rearm();
        return 0;
    }
    return 1;
}

static void send(unsigned char v)
{
    SUBST = v;
    REQ_WR += v;
    BL_Kline_SendByte_Blocking(v);
}

void BL_Kline_KwpProtocol_SM(void)
{
    unsigned t = KC(9) ? 0 : TIMER, st, w;
    unsigned char b;
    unsigned long r;

    if (IN_BOOT)
        st = (unsigned)q_BL_Kline_GetChannelStatus(0);
    else
        st = (unsigned)((fn1l)FN(0x00242UL))(0);
    if (IN_BOOT)
        q_BL_Kline_RxByte_ToBuf(0, &w);
    else
        ((fn2)FN(0x00246UL))(0, (unsigned)&w);
    b = (unsigned char)w;

    switch (STATE) {
    case 0:                             /* the wake byte */
        if (SESSION != 0 || b != 0xE0)
            break;
        r = baud(0x28A0, 0);
        RELOAD_LO = (unsigned)r;
        RELOAD_HI = (unsigned)(r >> 16);
        set_baud(r);
        TIMER = 0;
        SESSION = 1;
        kwp_comms_flags = 0;            /* (the asm cleared its bit 8 first) */
        KWP_SecAccess_GrantFromFlashFlags();
        TYPE_IDX = 0;
        E765 = 0;
        THR_A = 0x19;
        THR_B = 0x37;
        P3_TIMEOUT = 5000;
        REQ = REQ_BUF;
        BUF_BASE = REQ_BUF;
        BUF_LIMIT = 0xFF;
        if (IN_BOOT) {
            CommObj_SetPendingByHandle(1);
            CommObj_SetPendingByHandle(2);
        } else
            ((fn3l)FN(0xA041CUL))(4, 0, 0);
        _putbit(1, bl_prog_comm_flags, 3);
        _putbit(1, bl_prog_comm_flags, 7);
        _putbit(1, bl_prog_comm_flags, 9);
        STATE = 1;
        DRV_READY = 1;
        break;

    case 1:                             /* a request's format byte */
        if (KC(11) && !PC(13)) {
            restart();
            break;
        }
        if (t != 0 && ((unsigned long)RELOAD_HI << 16 | RELOAD_LO) < 50000)
            t--;
        if ((t <= (unsigned)(P3_TIMEOUT + 1) && t + 1 >= THR_B) || (PC(3) && t >= 7)) {
            if (PC(13)) {
                _putbit(1, bl_prog_comm_flags, 1);
                COPY_PTR = REQ;
                REQ += PROG_LEN - 1;
            }
            REQ_WR = b;
            PCI = b;
            if (b & 0x3F) {
                PHASE = b & 0x3F;
                MSG_LEN = PHASE;
                _putbit(0, bl_prog_comm_flags, 8);
            } else
                _putbit(1, bl_prog_comm_flags, 8);
            if (b & 0xC0)
                STATE = 2;
            else
                STATE = PC(8) ? 4 : 5;
            restart();
            _putbit(1, bl_prog_comm_flags, 9);
            _putbit(0, bl_prog_comm_flags, 7);
            _putbit(0, kwp_comms_flags, 8);
        } else if (PC(13))
            ;
        else if (t > (unsigned)(P3_TIMEOUT + 1) || (PC(3) && t < 7)) {
            rx_off();
            _putbit(1, bl_prog_comm_flags, 0);
        } else {
            restart();
            _putbit(1, kwp_comms_flags, 8);
        }
        break;

    case 2:                             /* the target address */
        if (t > 0x15) {
            KWP_Set_TimingCounter_22();
            break;
        }
        REQ_WR += b;
        RST_PREV = b;
        restart();
        STATE = 3;
        break;

    case 3:                             /* the source address */
        if (t > 0x15) {
            KWP_Set_TimingCounter_22();
            break;
        }
        REQ_WR += b;
        RST = b;
        restart();
        STATE = PC(8) ? 4 : 5;
        break;

    case 4:                             /* the length byte */
        if (t > 0x15) {
            KWP_Set_TimingCounter_22();
            break;
        }
        PHASE = b;
        if (b == 0) {
            KWP_Set_TimingCounter_22();
            break;
        }
        MSG_LEN = b;
        REQ_WR += b;
        LEN_EXT = b;
        restart();
        STATE = 5;
        break;

    case 5:                             /* the SID */
        if (t > 0x15) {
            KWP_Set_TimingCounter_22();
            break;
        }
        if (PHASE > BUF_LIMIT)
            _putbit(1, bl_prog_comm_flags, 6);
        REQ_WR += b;
        if (PC(13))
            PROG_FMT = b;
        else
            SID = b;
        restart();
        if (PHASE == 1)
            STATE = 7;
        else {
            PHASE--;
            STATE = 6;
        }
        break;

    case 6:                             /* the data bytes */
        BL_Kline_ProtoState6(t, b);
        break;

    case 7:                             /* the checksum */
        if (t > 0x15) {
            KWP_Set_TimingCounter_22();
            break;
        }
        SESSION = 4;
        restart();
        set_baud(baud(0x93E0, 4));      /* 300000 baud */
        _putbit(0, bl_prog_comm_flags, 9);
        _putbit(1, bl_prog_comm_flags, 14);
        _putbit(1, bl_prog_comm_flags, 15);
        REQ_RD = b;
        STATE = 8;
        break;

    case 8:                             /* the turnaround */
        if (t + 0x0F <= THR_A)
            break;
        rx_off();
        _putbit(1, bl_prog_comm_flags, 5);
        _putbit(1, bl_prog_comm_flags, 11);
        _putbit(1, bl_prog_comm_flags, 15);
        restart();
        break;

    case 9:
        if (!echoed(st, b))
            break;
        send(RST_PREV);
        STATE = 0x0A;
        restart();
        break;

    case 10:
        if (!echoed(st, b))
            break;
        send(RST);
        restart();
        STATE = PC(8) ? 0x0B : 0x0C;
        break;

    case 11:
        if (!echoed(st, b))
            break;
        send(LEN_EXT);
        STATE = 0x0C;
        restart();
        break;

    case 12:
        if (!echoed(st, b))
            break;
        send(SID);
        PHASE--;
        restart();
        STATE = PHASE == 0 ? 0x0E : 0x0D;
        break;

    case 13:                            /* the response's data */
        if (!echoed(st, b))
            break;
        send(B(BUF_BASE));
        PHASE--;
        restart();
        if (PHASE == 0)
            STATE = 0x0E;
        else
            BUF_BASE++;
        break;

    case 14:                            /* the checksum */
        if (!echoed(st, b))
            break;
        SUBST = REQ_WR;
        BL_Kline_SendByte_Blocking(REQ_WR);
        STATE = 0x0F;
        restart();
        break;

    case 15:                            /* the response's end */
        if (!echoed(st, b))
            break;
        if (PC(12)) {
            _putbit(0, bl_prog_comm_flags, 12);
            BUF_BASE = REQ_BUF;
            REQ = REQ_BUF;
        } else
            BUF_BASE = REQ;
        STATE = 1;
        restart();
        if (KC(13)) {
            REC_FMT &= 0xBF;
            KWP_ServiceTable_Dispatch(0x0610, 0, TICK_A0, TICK_A1);
        }
        _putbit(0, kwp_comms_flags, 7);
        if (!PC(13)) {
            _putbit(1, kwp_comms_flags, 9);
            _putbit(1, kwp_comms_flags, 8);
        }
        break;
    }

    if (REQ >= REQ_END || BUF_BASE >= REQ_END) {
        BUF_BASE = REQ_BUF;
        REQ = REQ_BUF;
        _putbit(1, bl_prog_comm_flags, 0);
    }
}
