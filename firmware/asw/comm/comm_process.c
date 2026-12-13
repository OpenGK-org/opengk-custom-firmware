/*
 * The KWP services that serve the OBD modes: SID BAH (the manufacturer's
 * DTC list: the request's selector 0 and group 0 or FF00H, the count, then
 * each DTC's code and status while the buffer has room; NRC 79H a wrong
 * length, 12H a wrong selector or group with low bits, 31H another group),
 * SID 12H (the freeze frame: the request's record, FFH all of them while
 * kwp_comms_flags bit 11 carries the iteration from one request to the
 * next, and group 0; NRC 22H none stored, 11H the OBD services off), the
 * OBD mode handlers (modes 01/02 the PIDs, 03/07 the DTCs, 04 the learned
 * values' reset, 06/09 the test results and vehicle info: each requested
 * id's answer after the request, NRC 7FH none answered, kwp_comms_flags
 * bit 10 the request not served), and the mode 02 frame
 * (KWP_ReadFreezeFrameRecord: the stored DTC and 11 PIDs, 12H bytes).
 *
 * All far, reached through the SID and mode tables in data_0xa0500.a66
 * (the section was pinned at 0A2DDAH; nothing else refers to it). Registers
 * the assembly passed on without setting are `c166_regparam` parameters:
 * KWP_SIDBA_MfgReadDTC's R6 (the count KWP_GetDTCRecordByStatus returns
 * when kwp_dtc_mem_sel is neither 0 nor 1), and the R13 that
 * KWP_OBD_Mode01_02 passes to KWP_ReadRecord_Fmt2 (then
 * Get_DTC_Record_2's result): the assembly passed the R13 the previous
 * call left for the second PID on, this passes its own each time.
 * KWP_ReadFreezeFrameRecord passes its R13 (the record, 0) to both
 * Get_DTC_Record_2 calls, as Get_DTC_Record_2 keeps R13. Replaces
 * comm_process.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "bits.h"

void KWP_SIDBA_MfgReadDTC(unsigned r6 __attribute__((c166_regparam("R6")))) __asm__("KWP_SIDBA_MFGREADDTC");
void KWP_SID12_ReadFreezeFrameData(void) __asm__("KWP_SID12_READFREEZEFRAMEDATA");
void KWP_OBD_Mode01_02(unsigned r13 __attribute__((c166_regparam("R13"))))
    __asm__("KWP_OBD_MODE01_02");
void KWP_OBD_Mode03_07(void) __asm__("KWP_OBD_MODE03_07");
void KWP_OBD_Mode04(void) __asm__("KWP_OBD_MODE04");
void KWP_OBD_Mode06_09(void) __asm__("KWP_OBD_MODE06_09");
unsigned char KWP_ReadFreezeFrameRecord(unsigned char *out, unsigned rec) __asm__("KWP_READFREEZEFRAMERECORD");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define REQ ((unsigned char *)U16(kwp_req_ptr))
#define NOT_SERVED() _putbit(1, kwp_comms_flags, 10)

void KWP_SIDBA_MfgReadDTC(unsigned r6 __attribute__((c166_regparam("R6"))))
{
    unsigned group;
    unsigned char n, j;

    if (U16(kwp_msg_len) != 4) {
        U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    U8(kwp_nrc) = 0;
    group = (unsigned)REQ[1] << 8 | REQ[2];
    if (group != KWP_DTC_GROUP_0x0000_POWERTRAIN && group != KWP_DTC_GROUP_0xFF00_ALL) {
        U8(kwp_nrc) = (group & 0x3FFF) != 0 ? KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED : KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
        return;
    }
    if (REQ[0] != 0) {
        U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        return;
    }
    n = KWP_GetDTCRecordByStatus(REQ, 3, 0xFF, r6, 0);   /* the count: no DTC used */
    if (n == 0xFF) {
        U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        return;
    }
    *REQ = n;
    U16(kwp_req_ptr)++;
    U16(kwp_msg_len) = 2;
    for (j = 0; U16(kwp_msg_len) + 3 <= U16(kwp_buf_limit) && j < n; j++) {
        KWP_GetDTCRecordByStatus(REQ, 3, j, j, n);
        U16(kwp_req_ptr) += 3;
        U16(kwp_msg_len) += 3;
    }
    U16(kwp_req_ptr) = U16(kwp_buf_base);
    U8(kwp_nrc) = 0;
}

void KWP_SID12_ReadFreezeFrameData(void)
{
    unsigned char r;

    if (U16(kwp_msg_len) != 3) {
        U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    U8(kwp_nrc) = 0;
    if (TST(kwp_comms_flags, 11))                   /* the next frame of FFH */
        REQ[2]++;
    else if (REQ[1] != 0)
        U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    else
        REQ[2] = REQ[0] == 0xFF ? 0 : REQ[0];
    if (U8(kwp_nrc) != 0)
        return;
    do {
        r = KWP_ReadFreezeFrameRecord(REQ + 3, REQ[2]);
        if (r == 0xFE) {
            U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        } else if (r == 0xFF) {
            U8(kwp_nrc) = KWP_NRC_0x11_SERVICE_NOT_SUPPORTED;
        } else {
            U16(kwp_msg_len) = r + 3U;
            U8(kwp_nrc) = 0;
        }
        REQ[2]++;
    } while (REQ[2] == 0 && U8(kwp_nrc) != 0 && REQ[0] == 0xFF);
    if (REQ[0] == 0xFF)
        _putbit(1, kwp_comms_flags, 11);
    else
        _putbit(0, kwp_comms_flags, 11);
    if (U8(kwp_nrc) != 0) {
        _putbit(0, kwp_comms_flags, 11);
        if (U16(kwp_msg_len) != 3)
            NOT_SERVED();
        return;
    }
    REQ[2]--;
    REQ[U16(kwp_msg_len)] = REQ[1];
    REQ[1 + U16(kwp_msg_len)] = REQ[3];
    REQ[2 + U16(kwp_msg_len)] = REQ[4];
    REQ[4] = REQ[2];
    U16(kwp_buf_base) = (unsigned)(REQ + 4);
}

/* modes 01/02: each requested PID (mode 02: PID and frame) answered after
   the request */
void KWP_OBD_Mode01_02(unsigned r13 __attribute__((c166_regparam("R13"))))
{
    unsigned n, fmt2;
    unsigned char *q, r, j;

    if (!(U8(kwp_req_sid) == KWP_SID_0x01_OBD_CURRENT_DATA && U16(kwp_msg_len) >= 2 && U16(kwp_msg_len) <= 7) &&
        !(U8(kwp_req_sid) == KWP_SID_0x02_OBD_FREEZE_FRAME && U16(kwp_msg_len) >= 3 && U16(kwp_msg_len) <= 7)) {
        NOT_SERVED();
        return;
    }
    U8(kwp_nrc) = 0x7F;
    fmt2 = U8(kwp_req_sid) != KWP_SID_0x01_OBD_CURRENT_DATA;
    n = U16(kwp_msg_len) - 1;
    if (fmt2)
        n >>= 1;
    q = REQ + (fmt2 ? 2 * n : n);
    U16(kwp_buf_base) = (unsigned)q;
    for (j = 0; j < n; j++) {
        if (fmt2) {
            q[0] = REQ[2U * j];
            q[1] = REQ[2U * j + 1];
            r = KWP_ReadRecord_Fmt2(q, r13);
        } else {
            *q = REQ[j];
            r = KWP_OBD_Svc01_ReadPID(q);
        }
        if (r == 0xFF || r == 0xFE) {
            q--;
        } else {
            q += r;
            U8(kwp_nrc) = 0;
        }
        q++;
    }
    U16(kwp_msg_len) = (unsigned)q - U16(kwp_buf_base) + 1;
    if (U8(kwp_nrc) == 0x7F)
        NOT_SERVED();
}

/* modes 03/07: the DTCs */
void KWP_OBD_Mode03_07(void)
{
    unsigned char r;

    if (U16(kwp_msg_len) != 1) {
        NOT_SERVED();
        return;
    }
    r = KWP_ReadRecord_Single(REQ, U8(kwp_req_sid));
    if (r == 0xFF) {
        NOT_SERVED();
    } else {
        U8(kwp_nrc) = 0;
        U16(kwp_msg_len) = r + 1U;
    }
    U16(kwp_req_ptr) = U16(kwp_buf_base);
}

/* mode 04: clear the emission-related diagnostic information (fault memory,
   freeze frames, readiness, monitor states) */
void KWP_OBD_Mode04(void)
{
    unsigned char r;

    if (U16(kwp_msg_len) != 1) {
        NOT_SERVED();
        return;
    }
    r = KWP_OBD_ClearDiagInfo();
    if (r == 0xFD) {
        U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    } else if (r == 0xFF) {
        NOT_SERVED();
    } else {
        U16(kwp_msg_len) = 1;
        U8(kwp_nrc) = 0;
    }
    U16(kwp_req_ptr) = U16(kwp_buf_base);
}

/* modes 06/09: each requested id answered after the request (the
   answer's length counts the id) */
void KWP_OBD_Mode06_09(void)
{
    unsigned n;
    unsigned char *q, r, j, m06;

    if (U16(kwp_msg_len) < 2 || U16(kwp_msg_len) > 7) {
        NOT_SERVED();
        return;
    }
    U8(kwp_nrc) = 0x7F;
    m06 = U8(kwp_req_sid) == KWP_SID_0x06_OBD_TEST_RESULTS;
    n = U16(kwp_msg_len) - 1;
    q = REQ + n;
    U16(kwp_buf_base) = (unsigned)q;
    for (j = 0; j < n; j++) {
        *q = REQ[j];
        r = m06 ? KWP_OBD_Svc06_ReadMonitor(q) : KWP_OBD_Svc09_VehicleInfo(q);
        if (r == 0xFF || r == 0xFE) {
            q--;
        } else {
            q += r - 1U;
            U8(kwp_nrc) = 0;
        }
        q++;
    }
    U16(kwp_msg_len) = (unsigned)q - U16(kwp_buf_base) + 1;
    if (U8(kwp_nrc) == 0x7F)
        NOT_SERVED();
}

/* the mode 02 frame 0: the DTC, then PIDs 0CH, 0DH, 04H, 05H, 03H, 06H,
   07H, 0EH, 0FH, 10H, 11H */
unsigned char KWP_ReadFreezeFrameRecord(unsigned char *out, unsigned rec)
{
    unsigned w;
    unsigned char a;

    if (!FLAG(conf_fmy_obd))
        return 0xFF;
    if ((unsigned char)rec != 0 || !TST(obd_sf, 4))
        return 0xFE;
    w = Get_DTC_Record_2(U8(obd_ff_mon_id), rec);
    *out++ = (unsigned char)(w >> 8);
    w = Get_DTC_Record_2(U8(obd_ff_mon_id), rec);
    *out++ = (unsigned char)w;
    OBD_Scale_RPM(out, U16(obd_ff_rpm));
    out += 2;
    *out++ = U8(obd_ff_vs);
    *out++ = U8(obd_ff_load);
    *out++ = OBD_Scale_Temp(U8(obd_ff_tco));
    if (FLAG(conf_lam_fitted)) {
        *out++ = OBD_Scale_FuelSys(U16(obd_ff_lam_carrier), U8(obd_ff_lam_ready));
        *out++ = 0;
        *out++ = OBD_Scale_FuelTrim(U16(obd_ff_ti_lam));
        *out++ = 0;
        *out++ = OBD_Scale_FuelTrim(U16(obd_ff_lam_ad));
        *out++ = 0;
    } else {
        for (a = 0; a < 6; a++)
            *out++ = 0;
    }
    a = U8(obd_ff_iga) < 0x17 ? 0x17 : U8(obd_ff_iga);
    *out++ = (unsigned char)Sat_Sub_U16(0x110, (unsigned char)Mul_Q8_U8(a, 0xC0));
    *out++ = OBD_Scale_Temp(U8(obd_ff_tia));
    w = Read_MulDiv_MD(U16(obd_ff_maf), 0xDE);
    *out++ = (unsigned char)(w >> 8);
    *out++ = (unsigned char)w;
    *out = U8(obd_ff_tps_raw);
    return 0x12;
}
