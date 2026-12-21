/*
 * The bootloader's K-line session tick (page 0's 232H): what the protocol
 * state machine received is handed to the services (page 0's table at
 * 610H), the response built and its sending started, the P2/P3 timeouts
 * watched. In the assembly the tick ran on into four helper blocks and the
 * response's sending (KWP_SessionTick_SendResponse, ?KWP_SessionTick_Helper1-4)
 * by jumps, all leaving through the tick's own epilogue: none could be
 * entered on its own (Helper3/4 had no caller at all), so they are static
 * parts of this one function now.
 *
 * bl_prog_comm_flags (0FD02H): 0 restart, 1 a request's echo, 2/3 the
 * request's state, 5, 6 a length error, 9 P2 running, 11 a response to
 * send, 13 a request copied for later (0E77CH), 14/15 the receive/response
 * phase. kwp_comms_flags (0FD00H): 7 a response pending, 8/9 the timers,
 * 10 no response (a deferred one), 11 a response under way, 12 the
 * session's timing given, 13 a deferred change. The K-line's rate: the
 * session's (0E772H) or, for the programming session's responses, 300000
 * baud (BL_Kline_GetAchievableBaudrate_Wrapper for 493E0H, then set); through page 0's pointers
 * (24AH, 24EH) while the application runs.
 *
 * The erased words at 08D7D0H-08D7FBH (see docs/c-migration.md) sat in the
 * deferred change's path: they ran as BSET R15.15, then BSET
 * bl_mode_status_flags.15 and MUL R5,R0 before the 300000-baud setting
 * (direct calls, whatever bit 5 says). Kept: bit 15 is set there (nothing
 * reads it, nor R15 or MD after).
 *
 * And the deferred response's state machine (BL_Prog_DeferredResponse_SM),
 * which only the tick calls: the 300000-baud switch for a response, then
 * the first byte sent once P2 has passed.
 *
 * Far; callers read nothing they leave.
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

void KWP_Session_Tick(unsigned a0, unsigned a1) __asm__("KWP_SESSION_TICK");
void BL_Prog_DeferredResponse_SM(void) __asm__("BL_PROG_DEFERREDRESPONSE_SM");

typedef void (*fn0)(void);
typedef void (*fn2)(unsigned, unsigned);
typedef unsigned long (*fn3l)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define HW(lin) (*(const unsigned _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define REQ       W(kwp_req_ptr__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define NRC       B(kwp_nrc__addr)
#define TIMER     W(kwp_timing_counter__addr)
#define SID_BYTE  B(bl_kwp_sid__addr)
#define REQ_SID   B(kwp_req_sid__addr)           /* the request's SID */
#define PCI       B(0xE76AU)            /* kwp_hdr_fmt */
#define HDR_TGT   B(0xE76BU)            /* kwp_hdr_tgt: the target address */
#define HDR_SRC   B(0xE76CU)            /* kwp_hdr_src: the source address */
#define TICK_A0   W(0xE76EU)
#define TICK_A1   W(0xE770U)
#define RELOAD_LO W(bl_kline_baud_reload_lo__addr)
#define RELOAD_HI W(bl_kline_baud_reload_hi__addr)
#define RESP_PTR  W(0xE77AU)            /* kwp_prog_resp_ptr */
#define COPY_PTR  W(0xE77CU)
#define REQ_RD    B(0xE77EU)
#define REQ_WR    B(0xE77FU)
#define PHASE     B(0xE780U)            /* kwp_resp_phase */
#define PROG_LEN  B(0xE781U)            /* kwp_prog_msg_len */
#define PROTO     B(bl_kline_proto_state__addr)
#define PROG_PHASE B(0xE785U)
#define PROG_SID  B(0xE786U)
#define SUBSTATE  B(0xE783U)            /* bl_kline_proto_substate */
#define DRIVER_RDY B(0xE784U)           /* bl_flash_driver_ready */
#define THR_A     B(kwp_timing_thr_a__addr)            /* the P2 thresholds */
#define THR_B     B(kwp_timing_thr_b__addr)
#define P3        W(kwp_session_p3_timeout__addr)

#define PC(n)      _getbit(bl_prog_comm_flags, n)
#define SET_PC(n)  _putbit(1, bl_prog_comm_flags, n)
#define CLR_PC(n)  _putbit(0, bl_prog_comm_flags, n)
#define KC(n)      _getbit(kwp_comms_flags, n)
#define SET_KC(n)  _putbit(1, kwp_comms_flags, n)
#define CLR_KC(n)  _putbit(0, kwp_comms_flags, n)

static unsigned char session_type(void)
{
    unsigned off = HW(0x00614UL) + B(kwp_session_type_idx__addr), page = HW(0x00616UL);

    return page_byte(page, off);
}

static void app_hook(unsigned long at)
{
    if (!IN_BOOT)
        ((fn0)FN(at))();
}

/* the session's K-line rate again */
static void session_baud(void)
{
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, RELOAD_LO, RELOAD_HI);
    else
        ((fn3l)FN(0x0024EUL))(0, RELOAD_LO, RELOAD_HI);
}

/* 300000 baud while the response waits for P2min: the session's rate is
   set again (session_baud) before its first byte goes out. At that rate a
   pulse of a few us on the K-line is a frame within 40 us, which in
   protocol state 8 delays the response: a busy-line check
   (docs/firmware/kwp-transports.md) */
static void fast_baud(void)
{
    unsigned long r;

    if (IN_BOOT) {
        r = IN_BOOT ? BL_Kline_GetAchievableBaudrate_Wrapper(0, 0x93E0, 4) : ((fn3l)FN(0x0024AUL))(0, 0x93E0, 4);
        BL_Kline_SetBaudrate_Wrapper(0, (unsigned)r, (unsigned)(r >> 16));
    } else {
        r = IN_BOOT ? BL_Kline_GetAchievableBaudrate_Wrapper(0, 0x93E0, 4) : ((fn3l)FN(0x0024AUL))(0, 0x93E0, 4);
        ((fn3l)FN(0x0024EUL))(0, (unsigned)r, (unsigned)(r >> 16));
    }
}

static void response(void)
{
    if (NRC != 0)
        BL_KWP_Build_NegResponse();
    else
        KWP_Build_PosResponse();
}

/* the response sent: built, the rate set (unless a request was copied),
   then the deferred response's state machine */
static void send_response(void)
{
    if (!PC(1) && HDR_SRC == 0x11) {
        HDR_SRC = HDR_TGT;
        HDR_TGT = 0x11;
    }
    PHASE = (unsigned char)MSG_LEN;
    RESP_PTR = BUF_BASE;
    response();
    PROG_PHASE = PHASE;
    if (!PC(13)) {
        fast_baud();
        PROTO = 8;
    }
    SET_PC(11);
    BL_Prog_DeferredResponse_SM();
}

/* no request: the P2/P3 timeouts of a pending response */
static void idle(void)
{
    unsigned char late = 0;

    if (!KC(7))
        return;
    if (KC(12)) {
        switch (session_type()) {
        case KWP_SESSION_0x81_DEFAULT:
        case KWP_SESSION_0x82_PERIODIC_TX:
            if (TIMER > 0x19)
                late = 1;
            break;
        case KWP_SESSION_0x85_FLASH_REPROGRAMMING:
            if (TIMER > 0x12C)
                late = 1;
            break;
        }
    } else if (KC(11)) {
        if (TIMER > 5000)
            late = 1;
    } else if (TIMER > 0x32) {
        late = 1;
        if (REQ_SID == KWP_SID_0x81_START_COMMUNICATION)
            KWP_Session_ResetToDefault();
    }
    if (late) {
        PROTO = 1;
        REQ = BUF_BASE;
        CLR_KC(7);
        SET_KC(8);
    }
}

/* between requests: P2 past 15H ends the request (or the session) */
static void between(void)
{
    unsigned t;

    app_hook(app_if_kwp_hook_pre__addr);
    t = KC(9) ? 0 : TIMER;
    if (PC(9) && t > 0x15) {
        if (PC(7))
            KWP_Session_ResetToDefault();
        else {
            PROTO = 1;
            REQ = BUF_BASE;
            SET_KC(9);
            SET_KC(8);
            TIMER -= 0x16;
            CLR_PC(9);
        }
    }
    _putbit(PC(14), bl_prog_comm_flags, 15);
    app_hook(app_if_kwp_hook_post__addr);
}

/* the K-line's receive: a byte read into a stack word and dropped, both
   interrupts back on (page 0's pointers at 246H/252H; the receive through
   the bootloader's own wrapper while it runs) */
static void rx_rearm(void)
{
    unsigned b;

    if (IN_BOOT)
        q_BL_Kline_RxByte_ToBuf(0, &b);
    else
        ((fn2)FN(0x00246UL))(0, (unsigned)&b);
    ((fn2)FN(0x00252UL))(0, 6);
}

/* a response being sent (the flash driver ready): bl_prog_comm_flags bit 5
   the 300000-baud switch for the next one (protocol state 8); else, once
   the P2 minimum (or with bit 4 the minimum + 10) has passed, the session's
   rate back, the timing for a copied request (bit 13: from SID 83H's sets
   or the defaults), and the response's first byte sent (the protocol's
   state 9, 0BH or 0CH by its PCI and bit 8) */
void BL_Prog_DeferredResponse_SM(void)
{
    if (DRIVER_RDY != 1) {
        BL_Stub_Empty_08c7f4();
        return;
    }
    if (PC(5)) {
        fast_baud();
        BUF_BASE = RESP_PTR;
        CLR_PC(5);
        SET_PC(4);
        PROTO = 8;
        if (!IN_BOOT)
            rx_rearm();
        return;
    }
    if (!((!PC(4) && (unsigned)THR_A + 1 <= TIMER) || (PC(4) && (unsigned)THR_A + 10 < TIMER)))
        return;
    if (PC(13)) {
        if (KC(12)) {
            THR_A = 6;
            THR_B = 0;
            P3 = 4;
        } else {
            THR_A = 0x19;
            THR_B = 5;
            P3 = 0x17;
        }
    }
    session_baud();
    CLR_PC(11);
    CLR_PC(4);
    if (!IN_BOOT)
        rx_rearm();
    PHASE = PROG_PHASE;
    SET_KC(7);
    SET_KC(9);
    TIMER = 0;
    if (PCI & 0xC0)
        PROTO = 9;
    else if (PC(8))
        PROTO = 0x0B;
    else
        PROTO = 0x0C;
    REQ_WR = PCI;
    SUBSTATE = REQ_WR;
    BL_Kline_SendByte_Blocking(SUBSTATE);
}

void KWP_Session_Tick(unsigned a0, unsigned a1)
{
    unsigned char sid, pci, late = 0;
    unsigned n;

    TICK_A0 = a0;
    TICK_A1 = a1;
    if (PC(0)) {
        KWP_Session_ResetToDefault();
        return;
    }
    if (!PC(15) && !PC(9)) {
        idle();
        return;
    }
    if (!PC(14) && !PC(11))
        goto responding;
    if (PC(14))
        CLR_PC(11);
    if (PC(11))
        goto deferred;
    CLR_PC(14);
    CLR_PC(1);
    if (REQ_WR != REQ_RD) {                 /* the checksum wrong: the request dropped */
        app_hook(app_if_kwp_hook_pre__addr);
        if (PC(13))
            REQ = COPY_PTR;
        else {
            W(kwp_comms_flags__addr) = 0;
            REQ = BUF_BASE;
            CLR_PC(15);
            SET_KC(9);
            SET_KC(8);
        }
        session_baud();
        CLR_PC(15);
        CLR_PC(5);
        SET_KC(10);
        app_hook(app_if_kwp_hook_post__addr);
        goto deferred;
    }
    sid = SID_BYTE;
    REQ_SID = sid;
    if (!PC(2) && (!PC(3) || sid != KWP_SID_0x81_START_COMMUNICATION)) {
        KWP_Session_ResetToDefault();
        goto deferred;
    }
    pci = PCI & 0xC0;
    if (!(pci == 0 || (pci == 0x80 && HDR_TGT == 0x11) || (pci == 0xC0 && HDR_TGT == 0x10)
          || ((pci == 0x40 || pci == 0xC0) && HDR_TGT == 0xFF))) {
        app_hook(app_if_kwp_hook_pre__addr);                /* not for this ECU (11H physical, 10H functional, FFH): dropped */
        session_baud();
        if (PC(13))
            REQ = COPY_PTR;
        else {
            REQ = BUF_BASE;
            CLR_PC(15);
            SET_KC(9);
            SET_KC(8);
        }
        SET_KC(10);
        app_hook(app_if_kwp_hook_post__addr);
        goto deferred;
    }
    if (PC(6)) {
        CLR_PC(6);
        NRC = KWP_NRC_0x10_GENERAL_REJECT;
    } else {
        if (PC(13)) {                       /* the request copied to 0E77CH on */
            REQ_SID = PROG_SID;
            if (MSG_LEN > 2)
                REQ -= MSG_LEN - 2;
            for (n = 0; (unsigned char)n < MSG_LEN - 1; n = (unsigned char)(n + 1)) {
                unsigned s = REQ++, d = COPY_PTR++;

                B(d) = B(s);
            }
            COPY_PTR -= MSG_LEN - 1;
            REQ = COPY_PTR;
            BUF_BASE = COPY_PTR;
            CLR_KC(13);
            BUF_BASE += MSG_LEN - 1;
        } else
            REQ = BUF_BASE;
        PROG_LEN = (unsigned char)MSG_LEN;
        KWP_ServiceTable_Dispatch(0x0610, 0, a0, a1);
        PHASE = (unsigned char)MSG_LEN;
    }
    if (!KC(10)) {
        response();
        RESP_PTR = BUF_BASE;
        PROG_PHASE = PHASE;
        SET_PC(11);
        goto deferred;
    }
    if (KC(11))
        goto deferred;
    app_hook(app_if_kwp_hook_pre__addr);
    session_baud();
    SET_KC(9);
    SET_KC(8);
    REQ = BUF_BASE;
    CLR_PC(15);
    app_hook(app_if_kwp_hook_post__addr);
deferred:
    if (!KC(10)) {
        BL_Prog_DeferredResponse_SM();
        return;
    }
    if (PC(3))
        KWP_Session_ResetToDefault();
    else if (PC(13) || !KC(11))
        PROTO = 1;
    CLR_KC(10);
    return;

responding:
    if (!KC(11)) {
        between();
        return;
    }
    if (KC(7)) {
        if (session_type() == KWP_SESSION_0x82_PERIODIC_TX) {
            if (KC(12) && TIMER > 0x19)
                late = 1;
            else if (TIMER > 0x32)
                late = 1;
        }
        if (TIMER > 5000)
            late = 1;
        if (late) {
            PROTO = 1;
            REQ = BUF_BASE;
            CLR_KC(7);
            SET_KC(9);
            SET_KC(8);
        }
    }
    if (PROTO != 1 && PROTO != 8)
        return;
    REQ_SID &= 0xBF;                                /* without KWP_RESPONSE_0x40_POSITIVE */
    if (PC(13)) {
        BUF_BASE += PROG_LEN - 1;
        MSG_LEN = PROG_LEN;
    }
    KWP_ServiceTable_Dispatch(0x0610, 0, a0, a1);
    if (!KC(10)) {
        send_response();
        return;
    }
    CLR_KC(10);
    if (!KC(11)) {
        app_hook(app_if_kwp_hook_pre__addr);
        session_baud();
        SET_KC(9);
        SET_KC(8);
        REQ = BUF_BASE;
    }
    /* the erased words (08D7D0H on) ran here: BSET R15.15 ..., then: */
    _putbit(1, bl_mode_status_flags, 15);
    {
        unsigned long r = BL_Kline_GetAchievableBaudrate_Wrapper(0, 0x93E0, 4);

        BL_Kline_SetBaudrate_Wrapper(0, (unsigned)r, (unsigned)(r >> 16));
    }
    PROTO = 8;
}
