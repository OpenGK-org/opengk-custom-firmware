/*
 * KWP service 17H, the status of a DTC: the request's status mask (not 0
 * in its low 14 bits, not FF00H), the DTC counted by it, its code, its
 * status byte (DTC_Status_Proc_4) and 13 bytes of its record and the ECU
 * state; NRC 79H a wrong length, 12H a wrong mask, 31H none.
 *
 * KWP_CountDTCByStatus takes the DTC from Count_DTC_By_Status(_2) when
 * kwp_c360 is 0 or 1; else it uses the index left in RL6 and the record
 * left in R9 by its caller, and Get_DTC_Record_1 returns the R13 it got,
 * the mask. These are its parameters here (`c166_regparam`), and
 * KWP_SID17_ReadStatusOfDTC, an entry of the SID table, passes on the R6
 * it got and its own R9 (kwp_buf_base), as the assembly did.
 *
 * All far. Callers read nothing else afterwards (tools/callers.py).
 * Replaces comm_status.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_SID17_ReadStatusOfDTC(unsigned r6 __attribute__((c166_regparam("R6")))) __asm__("KWP_SID17_READSTATUSOFDTC");
unsigned char KWP_CountDTCByStatus(unsigned char *out, unsigned mask,
                                   unsigned r6 __attribute__((c166_regparam("R6"))),
                                   const unsigned char *r9 __attribute__((c166_regparam("R9"))))
    __asm__("KWP_COUNTDTCBYSTATUS");
unsigned char DTC_Status_Proc_4(const unsigned char *rec) __asm__("DTC_STATUS_PROC_4");

unsigned char Count_DTC_By_Status(unsigned mask) __asm__("COUNT_DTC_BY_STATUS");
unsigned char Count_DTC_By_Status_2(unsigned mask) __asm__("COUNT_DTC_BY_STATUS_2");
unsigned Get_DTC_Record_1(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_1");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define ST dtc_status_work

void KWP_SID17_ReadStatusOfDTC(unsigned r6 __attribute__((c166_regparam("R6"))))
{
    unsigned char *p = (unsigned char *)U16(kwp_buf_base), n;
    const unsigned char *req = (const unsigned char *)U16(kwp_req_ptr);
    unsigned mask;

    if (U16(kwp_msg_len) != 3) {
        U8(kwp_nrc) = 0x79;
        return;
    }
    mask = (unsigned)req[0] << 8 | req[1];
    if ((mask & 0x3FFF) == 0 || mask == 0xFF00) {
        U8(kwp_nrc) = 0x12;
        return;
    }
    n = KWP_CountDTCByStatus(p + 1, mask, r6, p);
    if (n == 0xFF) {
        U8(kwp_nrc) = 0x31;
    } else if (n == 0xFE) {
        p[0] = 0;
        U16(kwp_msg_len) = 2;
        U8(kwp_nrc) = 0;
    } else {
        p[0] = 1;
        U16(kwp_msg_len) = n;
        U8(kwp_nrc) = 0;
    }
}

unsigned char KWP_CountDTCByStatus(unsigned char *out, unsigned mask,
                                   unsigned r6 __attribute__((c166_regparam("R6"))),
                                   const unsigned char *r9 __attribute__((c166_regparam("R9"))))
{
    unsigned char k = (unsigned char)r6, s;
    unsigned w;

    if (U8(kwp_c360) == 0)
        k = Count_DTC_By_Status_2(mask);
    else if (U8(kwp_c360) == 1)
        k = Count_DTC_By_Status(mask);
    if (k == 0xFF)
        return 0xFF;
    w = Get_DTC_Record_1(k, mask);
    *out++ = (unsigned char)(w >> 8);
    w = Get_DTC_Record_1(k, mask);
    *out++ = (unsigned char)w;
    if (U8(kwp_c360) == 0) {
        r9 = (const unsigned char *)0xD0D0U + 14U * k;
        *out++ = DTC_Status_Proc_4(r9);
    } else if (U8(kwp_c360) == 1) {
        r9 = (const unsigned char *)0xCE00U + 14U * k;
        *out++ = DTC_Status_Proc_4(r9);
    }
    *out++ = r9[4];
    *out++ = r9[5];
    *out++ = r9[6];
    *out++ = r9[7];
    *out++ = r9[1];
    *out++ = r9[2];
    *out++ = r9[3];
    *out++ = r9[8];
    *out++ = r9[9];
    *out++ = U8(kwp_d665);
    *out++ = U8(kwp_d664);
    *out++ = U8(diag_f87f);
    *out++ = (unsigned char)ZS_U16(trt_word);
    s = r9[0x0C] & 3;
    if (r9[0x0A] & 0x04)
        s |= 0x04;
    if (r9[0x0A] & 0x08)
        s |= 0x08;
    if (r9[0x0A] & 0x10)
        s |= 0x10;
    if (r9[0x0A] & 0x01)
        s |= 0x20;
    if (r9[0x0A] & 0x02)
        s |= 0x40;
    *out = s;
    return 0x13;
}

unsigned char DTC_Status_Proc_4(const unsigned char *rec)
{
    unsigned char r;

    ST = rec[0];
    r = ST & 0x0F;
    if (!(rec[0x0A] & 0x20))
        r |= 0x10;
    if (TST(ST, 6) && TST(ST, 5))
        r |= 0x60;
    else if (!TST(ST, 5) && rec[1] != 0)
        r |= 0x40;
    else if (!TST(ST, 6) && TST(ST, 5))
        r |= 0x20;
    if (TST(lv_conf_mis, 4)) {
        if (rec[0x0A] & 0x08)
            r |= 0x80;
    } else if (TST(ST, 6)) {
        r |= 0x80;
    }
    return r;
}
