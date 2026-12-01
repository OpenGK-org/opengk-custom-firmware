/*
 * DTC status byte processing and diagnosis status bits. Replaces sf.a66.
 *
 * The 7-byte records of work_readiness.a66: speed window (0 low, 2 high),
 * load window (1 low, 3 high), 4 status (bit 6 set once processed; bit 0
 * or 1 by obd_sf bit 1), 6 a constant 50H. Sort3_Bytes says whether a
 * record's windows contain another's; it returns in USR0 (_Bool), which
 * the callers test after the call. Get_Diag_Status_Bits' callers (cod.a66)
 * read RL4 only, the others' no registers (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

_Bool Sort3_Bytes(const unsigned char *a, const unsigned char *b) __asm__("SORT3_BYTES");
void DTC_Process_StatusByte(unsigned char *d, const unsigned char *s)
    __asm__("DTC_PROCESS_STATUSBYTE");
unsigned char Get_Diag_Status_Bits(unsigned i) __asm__("GET_DIAG_STATUS_BITS");

_Bool Sort3_Bytes(const unsigned char *a, const unsigned char *b)
{
    return a[0] <= b[0] && a[1] <= b[1] && a[2] >= b[2] && a[3] >= b[3];
}

/* The record's windows widened (by 0DH/0AH, or both ends to their mean
   when they are within 17H) and scaled (0.8 and 1.2 in Q7; the mean when
   that crosses), in the order the assembly reads and writes them. */
void DTC_Process_StatusByte(unsigned char *d, const unsigned char *s)
{
    unsigned char hi, lo;

    if (d[4] & 0x40)
        return;
    d[4] |= 0x40;
    if ((int)s[2] - (int)s[0] > 0x17) {
        d[0] = (unsigned char)Sat_Add_U8(s[0], 0x0D);
        d[2] = (unsigned char)sub_r12_13_ret_r4(s[2], 0x0A);
    } else {
        unsigned char m = (unsigned char)(((unsigned)s[0] + s[2]) >> 1);
        d[0] = m;
        d[2] = m;
    }
    hi = (unsigned char)Mul_S16_Q7_Sat(s[3], 0x66);
    d[3] = hi;
    lo = (unsigned char)Mul_S16_Q7_Sat(s[1], 0x99);
    d[1] = lo;
    if (hi <= lo) {
        unsigned char m = (unsigned char)(((unsigned)s[1] + s[3]) >> 1);
        d[1] = m;
        d[3] = m;
    }
    d[4] |= (obd_sf & 0x0002) ? 0x02 : 0x01;
    d[6] = 0x50;
}

static unsigned clear(const unsigned *map, unsigned i)
{
    return (map[i >> 4] & (1U << (i & 15))) == 0;
}

/* bit n set: index i's bit clear in the n-th bitmap */
unsigned char Get_Diag_Status_Bits(unsigned i)
{
    i = (unsigned char)i;
    return (unsigned char)(clear((const unsigned *)0xF854U, i) |
                           clear((const unsigned *)0xD70AU, i) << 1 |
                           clear((const unsigned *)0xF862U, i) << 2 |
                           clear((const unsigned *)0xF870U, i) << 3);
}
