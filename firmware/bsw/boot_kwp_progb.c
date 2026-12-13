/*
 * The bootloader's programming-session-B pieces: 10H StartDiagnosticSession
 * and 20H StopDiagnosticSession (comms table B) and SID 31H's routine 0FAH, which checks the MTOS loader
 * GKFlasher uploaded to RAM and runs it.
 *
 * 20H: the first call answers (kwp_comms_flags bit 13 set: the change
 * pending) with the standard timing (P3 5000, P2 37H) and the security
 * grant; the next, after the response went out, applies it: the K-line
 * back at the rate the table's descriptor at 28A0H asks for (the
 * bootloader's or, while the application runs, page 0's pointers at
 * 24AH/24EH), the timing bits cleared. Its callees get R15 as left (the
 * asm's leftovers are their callers').
 *
 * 0FAH: the image's header at 0C00CH against page 0's reference at 3FE8H
 * (6 bytes) and "MT"; a CRC-16 over 0C004H-0C008H's range (linear, from the
 * value at 0C012H) against 0C000H; then the application's hook (0A047AH,
 * not in the bootloader) and the loader's entry at 0C014H, which runs until
 * it returns. RL4: 0 run, 1 CRC wrong, 2 header wrong. The asm read the
 * range with page 0's rt_read_dword_far_r5r4 and set DPP0 back to 24H, its
 * value anyway.
 *
 * Far; callers read RL4 after the routine, nothing after 20H.
 */
#include <c166.h>
#include "tables.h"
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

void KWP_BL_SID_10_StartDiagSession_progB(void) __asm__("KWP_BL_SID_10_STARTDIAGSESSION_PROGB");
void KWP_BL_SID_20_StopDiagSession_progB(void) __asm__("KWP_BL_SID_20_STOPDIAGSESSION_PROGB");

typedef void (*fn0)(void);
typedef unsigned long (*fn3l)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define HB(lin) (*(const unsigned char _huge *)(lin))
#define HW(lin) (*(const unsigned _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define NRC       B(kwp_nrc__addr)
#define DRIVER_RDY B(0xE784U)           /* bl_flash_driver_ready */
#define RELOAD_LO W(bl_kline_baud_reload_lo__addr)            /* bl_kline_baud_reload */
#define RELOAD_HI W(bl_kline_baud_reload_hi__addr)
#define CUR_LO    W(0xE776U)            /* bl_flash_cur_addr: the rate asked for */
#define CUR_HI    W(0xE778U)
#define REQ       W(kwp_req_ptr__addr)
#define BUF_BASE  W(kwp_buf_base__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define P3        W(kwp_session_p3_timeout__addr)
#define THR_A     B(kwp_timing_thr_a__addr)
#define THR_B     B(kwp_timing_thr_b__addr)
#define SESSION_IDX B(kwp_session_type_idx__addr)
#define KC(n)     _getbit(kwp_comms_flags, n)
#define SET_KC(n) _putbit(1, kwp_comms_flags, n)
#define CLR_KC(n) _putbit(0, kwp_comms_flags, n)
#define SET_PC(n) _putbit(1, bl_prog_comm_flags, n)
#define CLR_PC(n) _putbit(0, bl_prog_comm_flags, n)

/* the K-line's achievable rate for a rate or a selector (the bootloader's
   or page 0's 24AH), and the session's set again (page 0's 24EH) */
static unsigned long baud_for(unsigned lo, unsigned hi)
{
    if (IN_BOOT)
        return BL_Kline_GetAchievableBaudrate_Wrapper(0, lo, hi);
    return ((fn3l)FN(0x0024AUL))(0, lo, hi);
}

static void session_baud(void)
{
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, RELOAD_LO, RELOAD_HI);
    else
        ((fn3l)FN(0x0024EUL))(0, RELOAD_LO, RELOAD_HI);
}

/* the session list's type i (page 0: 614H/616H, page:offset) */
static unsigned char session_type_at(unsigned char i)
{
    unsigned off = HW(0x00614UL) + i, page = HW(0x00616UL);

    return page_byte(page, off);
}

/* 10H StartDiagnosticSession of comms table B: the session type in the
   request (page 0's list, 610H: count, 614H: page:offset) with the K-line
   rate it asks for: the default (selector 28A0H's), one of page 0's five
   (408H on, by the request's second byte 1-5), or, with selector 06H, a
   24-bit rate of the request's own (up to 0FB770H, accepted when the
   achievable rate is within 2%: the deviation in per mille, the asm's MULU
   keeping the product's low word, MDL). The rate is set after the response
   went out (kwp_comms_flags bit 13). Type 82H with the flash driver ready
   copies the request for later (bl_prog_comm_flags bit 13); 85H enters
   programming. */
void KWP_BL_SID_10_StartDiagSession_progB(void)
{
    unsigned char *r = (unsigned char *)REQ, i, found = 0;
    unsigned len = MSG_LEN, n;
    unsigned long want, cur, dev;

    if (KC(13)) {                           /* after the response: the rate set */
        RELOAD_LO = CUR_LO;
        RELOAD_HI = CUR_HI;
        session_baud();
        CLR_KC(12);
        if (*(unsigned char *)REQ != KWP_SESSION_0x82_PERIODIC_TX) {
            THR_A = 0x19;
            KWP_SecAccess_GrantFromFlashFlags();
        }
        CLR_KC(13);
        return;
    }
    if (!(len == 2 || len == 3 || (len == 6 && r[1] == KWP_BAUD_0x06_GIVEN))) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    if (len == 3 && (r[1] < 1 || r[1] > 5)) {
        NRC = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
        return;
    }
    NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    for (i = 0; i < HB(0x00610UL) && !found; i++) {
        if (session_type_at(i) != *(unsigned char *)REQ)
            continue;
        NRC = 0;
        if (MSG_LEN == 2)
            cur = baud_for(0x28A0, 0);
        else if (((unsigned char *)REQ)[1] != 6) {
            unsigned k = (unsigned)((unsigned char *)REQ)[1] << 2;

            cur = baud_for(HW(0x00408UL + k), HW(0x0040AUL + k));
        } else {
            r = (unsigned char *)REQ;
            want = (unsigned long)r[2] << 16 | (unsigned)r[3] << 8 | r[4];
            if (want > 0x0FB770UL)
                NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            else {
                cur = baud_for((unsigned)want, (unsigned)(want >> 16));
                CUR_LO = (unsigned)cur;
                CUR_HI = (unsigned)(cur >> 16);
                if (want > ((unsigned long)CUR_HI << 16 | CUR_LO))
                    dev = q_rt_udiv32((unsigned)(((unsigned)want - CUR_LO) * 1000U), want);
                else
                    dev = q_rt_udiv32((unsigned)((CUR_LO - (unsigned)want) * 1000U), want);
                if (dev > 0x14)
                    NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            }
            goto checked;
        }
        CUR_LO = (unsigned)cur;
        CUR_HI = (unsigned)(cur >> 16);
checked:
        if (NRC == 0) {
            if (*(unsigned char *)REQ == KWP_SESSION_0x82_PERIODIC_TX) {
                if (DRIVER_RDY == 1) {
                    SET_KC(11);
                    SET_PC(13);
                    for (n = MSG_LEN - 1; n > 0; n--)
                        B(BUF_BASE + n - 1) = B(REQ + n - 1);
                } else
                    NRC = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
            } else {
                P3 = 5000;
                THR_B = 0x37;
                CLR_KC(11);
                CLR_PC(13);
                BUF_BASE = REQ;
            }
        }
        if (NRC == 0) {
            SET_KC(13);
            SESSION_IDX = i;
            if (*(unsigned char *)REQ == KWP_SESSION_0x85_FLASH_REPROGRAMMING)
                BL_EnterProgrammingSession();
        }
        found = 1;
    }
}

void KWP_BL_SID_20_StopDiagSession_progB(void)
{
    unsigned long r;

    if (!_getbit(kwp_comms_flags, 13)) {
        _putbit(0, kwp_comms_flags, 11);
        _putbit(0, bl_prog_comm_flags, 13);
        W(kwp_session_p3_timeout__addr) = 5000;              /* P3 */
        B(kwp_timing_thr_b__addr) = 0x37;              /* P2 */
        B(kwp_session_type_idx__addr) = 0;
        KWP_SecAccess_GrantFromFlashFlags();
        _putbit(1, kwp_comms_flags, 13);
        NRC = 0;
        return;
    }
    B(kwp_timing_thr_a__addr) = 0x19;
    (void)DRIVER_RDY;                   /* both branches the same */
    if (IN_BOOT)
        r = BL_Kline_GetAchievableBaudrate_Wrapper(0, 0x28A0, 0);
    else
        r = ((fn3l)FN(0x0024AUL))(0, 0x28A0, 0);
    RELOAD_LO = (unsigned)r;
    RELOAD_HI = (unsigned)(r >> 16);
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, RELOAD_LO, RELOAD_HI);
    else
        ((fn3l)FN(0x0024EUL))(0, RELOAD_LO, RELOAD_HI);
    _putbit(0, kwp_comms_flags, 12);
    _putbit(0, kwp_comms_flags, 13);
}

unsigned char BL_Routine_VerifyAndRunMTOS(void)
{
    unsigned i, crc;
    unsigned long p, end;

    for (i = 0; i < 6; i++)
        if (HB(0x03FE8UL + i) != HB(0x0C00CUL + i))
            return 2;
    if (HB(0x0C012UL) != 'M' || HB(0x0C013UL) != 'T')
        return 2;
    crc = W(0xC012U);
    p = (unsigned long)HW(0x0C006UL) << 16 | HW(0x0C004UL);
    for (;;) {
        end = (unsigned long)HW(0x0C00AUL) << 16 | HW(0x0C008UL);
        if (p > end)
            break;
        calculate_crc16_checksum((const unsigned char _huge *)p, &crc);
        p++;
    }
    if (crc != HW(0x0C000UL))
        return 1;
    if (!IN_BOOT)
        ((fn0)FN(app_if_stop_outputs__addr))();
    ((fn0)0x0000C014UL)();
    return 0;
}
