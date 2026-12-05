/*
 * KWP service 18H, the DTCs by status: the request's group (00H, FF00H)
 * and filter (00H: the stored DTCs, 02H: the pending ones, FAH: the
 * second fault memory's; 01H, 03H, FBH aren't served), the count, then each DTC's
 * code and status (3 bytes) while the buffer has room; NRC 79H a wrong
 * length, 12H a wrong filter, 31H another group.
 *
 * KWP_GetDTCRecordByStatus takes the count and the DTC from the fault
 * memory kwp_c360 selects (0, 1); else it uses the count left in RL6 and
 * the DTC left in RL7 by its caller, and Get_DTC_Record_1 returns the R13
 * it got, the filter. These are its parameters here (`c166_regparam`):
 * KWP_SID18_ReadDTCByStatus passes the filter it keeps in R6 and its
 * index in R7, as the assembly did.
 *
 * All far; comm_process.a66 calls KWP_GetDTCRecordByStatus too and reads
 * only RL4 afterwards (tools/callers.py). Replaces comm_sid18.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_SID18_ReadDTCByStatus(void) __asm__("KWP_SID18_READDTCBYSTATUS");
unsigned char KWP_GetDTCRecordByStatus(unsigned char *out, unsigned filter, unsigned idx,
                                       unsigned r6 __attribute__((c166_regparam("R6"))),
                                       unsigned r7 __attribute__((c166_regparam("R7"))))
    __asm__("KWP_GETDTCRECORDBYSTATUS");

unsigned Get_DTC_Record_1(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_1");
unsigned char DTC_Status_Proc_4(const unsigned char *rec) __asm__("DTC_STATUS_PROC_4");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define LIST_A ((const unsigned char *)0xC3DBU)
#define LIST_S ((const unsigned char *)0xC441U)
#define LIST_B ((const unsigned char *)0xCE8CU)               /* 2 bytes an entry */

unsigned char KWP_GetDTCRecordByStatus(unsigned char *out, unsigned filter, unsigned idx,
                                       unsigned r6 __attribute__((c166_regparam("R6"))),
                                       unsigned r7 __attribute__((c166_regparam("R7"))))
{
    unsigned char f = (unsigned char)filter, i = (unsigned char)idx, n = (unsigned char)r6, k = (unsigned char)r7;
    unsigned w;

    if (f != 0 && f != 3 && f != 5)
        return 0xFF;
    if (U8(kwp_c360) == 0)
        n = f == 0 ? U8(fmy_f_anz) : U8(fmy_s_f_anz);
    else if (U8(kwp_c360) == 1)
        n = U8(diag_c35f);
    if (i == 0xFF)
        return n;
    if (U8(kwp_c360) == 0)
        k = f == 0 ? LIST_A[i] : LIST_S[i];
    else if (U8(kwp_c360) == 1)
        k = LIST_B[2U * i];
    if (n == 0)
        return 0;
    w = Get_DTC_Record_1(k, filter);
    out[0] = (unsigned char)(w >> 8);
    w = Get_DTC_Record_1(k, filter);
    out[1] = (unsigned char)w;
    if (U8(kwp_c360) == 0)
        out[2] = DTC_Status_Proc_4((const unsigned char *)0xD0D0U + 14U * k);
    else if (U8(kwp_c360) == 1)
        out[2] = DTC_Status_Proc_4((const unsigned char *)0xCE00U + 14U * LIST_B[2U * i]);
    return n;
}

void KWP_SID18_ReadDTCByStatus(void)
{
    unsigned char *p = (unsigned char *)U16(kwp_buf_base), f, n, j;
    const unsigned char *req;
    unsigned group;

    U8(kwp_nrc) = 0;
    if (U16(kwp_msg_len) != 4) {
        U8(kwp_nrc) = 0x79;
        return;
    }
    req = (const unsigned char *)U16(kwp_req_ptr);
    group = (unsigned)req[1] << 8 | req[2];
    if (group != 0 && group != 0xFF00) {
        U8(kwp_nrc) = 0x31;
        return;
    }
    switch (req[0]) {
    case 0x00: f = 0; break;
    case 0x01: f = 1; break;
    case 0x02: f = 3; break;
    case 0x03: f = 4; break;
    case 0xFA: f = 5; break;
    case 0xFB: f = 6; break;
    default:
        U8(kwp_nrc) = 0x12;
        return;
    }
    n = KWP_GetDTCRecordByStatus(p, f, 0xFF, f, 0);    /* the count: no DTC used */
    if (n == 0xFF) {
        U8(kwp_nrc) = 0x12;
        return;
    }
    *p++ = n;
    U16(kwp_msg_len) = 2;
    for (j = 0; U16(kwp_msg_len) + 3 <= U16(kwp_buf_limit) && j < n; j++) {
        KWP_GetDTCRecordByStatus(p, f, j, f, j);
        p += 3;
        U16(kwp_msg_len) += 3;
    }
}
