/*
 * The bootloader's 83H AccessTimingParameters: 00H the limits, 02H the
 * active set (the default's when none is set), 03H a given set (accepted
 * only as the session type's own limits), 01H back to the defaults. The
 * session type (81H, 82H, 85H) from page 0's descriptor table (614H: its
 * page:offset, indexed by kwp_session_type_idx). The response's bytes:
 * P2min, P2max, P3min, P3max, P4min, from the response's second byte (82H
 * writes the first too).
 *
 * kwp_comms_flags bit 12: a set is given; bit 13: a change is pending,
 * which the next 01H or 03H applies (P2 thresholds at 0E65EH/0E65FH, P3 at
 * 0E54CH) after the response went out with the old timing.
 *
 * Far; callers read nothing it leaves in registers.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot_page.h"

void KWP_BL_SID_83_AccessTimingParameters(void) __asm__("KWP_BL_SID_83_ACCESSTIMINGPARAMETERS");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define HW(lin) (*(const unsigned _huge *)(lin))

#define REQ       (*(unsigned char **)kwp_req_ptr__addr)
#define OUT       (*(unsigned char **)kwp_buf_base__addr)
#define MSG_LEN   W(kwp_msg_len__addr)
#define NRC       B(kwp_nrc__addr)
#define THR_A     B(kwp_timing_thr_a__addr)
#define THR_B     B(kwp_timing_thr_b__addr)
#define P3_LIMIT  W(kwp_session_p3_timeout__addr)
#define GIVEN     12                    /* kwp_comms_flags */
#define PENDING   13

/* the session's type byte */
static unsigned char session_type(void)
{
    unsigned off = HW(0x00614UL), page = HW(0x00616UL);

    off += B(kwp_session_type_idx__addr);
    return page_byte(page, off);
}

/* the five bytes after the first */
static void put5(unsigned char *p, unsigned char a, unsigned char b, unsigned char c, unsigned char d,
                 unsigned char e)
{
    p[1] = a;
    p[2] = b;
    p[3] = c;
    p[4] = d;
    p[5] = e;
}

static int eq5(const unsigned char *r, unsigned char a, unsigned char b, unsigned char c, unsigned char d,
               unsigned char e)
{
    return r[1] == a && r[2] == b && r[3] == c && r[4] == d && r[5] == e;
}

/* the session type's limits (81H: 04 01 0A 14 00, 82H: 0C 01 00 01 00 and
   the first byte its own, 85H: 00 0C 0A 78 00); 0 for another type */
static int limits(unsigned char *p, unsigned char first82)
{
    switch (session_type()) {
    case KWP_SESSION_0x81_DEFAULT: put5(p, 0x04, 0x01, 0x0A, 0x14, 0x00); return 1;
    case KWP_SESSION_0x82_PERIODIC_TX: p[0] = first82; put5(p, 0x0C, 0x01, 0x00, 0x01, 0x00); return 1;
    case KWP_SESSION_0x85_FLASH_REPROGRAMMING: put5(p, 0x00, 0x0C, 0x0A, 0x78, 0x00); return 1;
    }
    return 0;
}

void KWP_BL_SID_83_AccessTimingParameters(void)
{
    unsigned char t;

    NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    switch (*REQ) {
    case 0x00:                          /* readLimits */
        if (MSG_LEN != 2) {
            NRC = KWP_NRC_0x79_WRONG_LENGTH;
            return;
        }
        MSG_LEN = 7;
        if (limits(OUT, 0x00))
            NRC = 0;
        return;
    case 0x01:                          /* setToDefault */
        if (_getbit(kwp_comms_flags, PENDING)) {
            THR_A = 0x19;
            THR_B = 0x37;
            P3_LIMIT = 0x1388;
            _putbit(0, kwp_comms_flags, GIVEN);
            _putbit(0, kwp_comms_flags, PENDING);
            return;
        }
        if (MSG_LEN != 2) {
            NRC = KWP_NRC_0x79_WRONG_LENGTH;
            return;
        }
        if (_getbit(bl_prog_comm_flags, 13)) {
            *OUT = 1;
            _putbit(0, kwp_comms_flags, GIVEN);
        } else
            _putbit(1, kwp_comms_flags, PENDING);
        NRC = 0;
        MSG_LEN = 2;
        return;
    case 0x02:                          /* readActive */
        if (MSG_LEN != 2) {
            NRC = KWP_NRC_0x79_WRONG_LENGTH;
            return;
        }
        MSG_LEN = 7;
        NRC = 0;
        if (_getbit(kwp_comms_flags, GIVEN))
            limits(OUT, 0x02);
        else {
            unsigned char *p = OUT;

            put5(p, 0x32, 0x02, 0x6E, 0x14, 0x0A);
        }
        return;
    case 0x03:                          /* setGiven */
        if (_getbit(kwp_comms_flags, PENDING)) {
            if (_getbit(kwp_comms_flags, GIVEN)) {
                t = session_type();
                if (t == KWP_SESSION_0x81_DEFAULT) {
                    THR_A = 0x02;
                    THR_B = 0x05;
                    P3_LIMIT = 0x1388;
                } else if (t == KWP_SESSION_0x85_FLASH_REPROGRAMMING) {
                    THR_A = 0x00;
                    THR_B = 0x05;
                    P3_LIMIT = 0x7530;
                }
            }
            _putbit(0, kwp_comms_flags, PENDING);
            return;
        }
        if (MSG_LEN != 7) {
            NRC = KWP_NRC_0x79_WRONG_LENGTH;
            return;
        }
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        MSG_LEN = 2;
        switch (session_type()) {
        case KWP_SESSION_0x81_DEFAULT:
            if (eq5(REQ, 0x04, 0x01, 0x0A, 0x14, 0x00)) {
                _putbit(1, kwp_comms_flags, PENDING);
                NRC = 0;
                _putbit(1, kwp_comms_flags, GIVEN);
            }
            break;
        case KWP_SESSION_0x82_PERIODIC_TX:
            if (eq5(REQ, 0x0C, 0x01, 0x00, 0x01, 0x00)) {
                *OUT = 3;
                _putbit(1, kwp_comms_flags, GIVEN);
                NRC = 0;
            }
            break;
        case KWP_SESSION_0x85_FLASH_REPROGRAMMING:
            if (eq5(REQ, 0x00, 0x0C, 0x0A, 0x78, 0x00)) {
                _putbit(1, kwp_comms_flags, GIVEN);
                _putbit(1, kwp_comms_flags, PENDING);
                NRC = 0;
            }
            break;
        }
        return;
    }
}
