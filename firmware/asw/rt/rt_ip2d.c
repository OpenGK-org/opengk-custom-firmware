/*
 * Runtime: 2D table lookups (a curve over one axis), linearly interpolated.
 *
 * Replaces rt_yword.a66, rt_yword_2.a66, rt_ybyte.a66 and rt_ybyte_2.a66, the
 * OEM's four variants: the breakpoints of the axis ("Y" in the OEM names) and
 * the table values are each bytes or words. Callers pass a descriptor in R12
 * and the axis input in R13.
 *
 * The descriptor gives the table and the axis as page offset and page:
 *
 *     data offset, data page, axis offset, axis page
 *
 * The axis starts with its breakpoint count n, then n ascending breakpoints;
 * the table has n values. Below the first breakpoint the result is the first
 * value, from the last one on the last value; on a breakpoint its value;
 * between two, the values interpolated and rounded half up.
 *
 * The assembly pointed DPP0 at the axis page during the search and read the
 * table with EXTP. The C reads both with EXTP (_far pointers built with
 * _mkfp) and leaves DPP0 alone, so an interrupt in the middle no longer sees
 * DPP0 pointing at a table. Every descriptor in the firmware has offsets
 * below 4000H (pages 24H-26H, the calibration), where both read the same
 * bytes.
 */
#include "ip.h"

struct ip2d {
    unsigned data, data_pag;
    unsigned axis, axis_pag;
};

unsigned Get_IP_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_WORD_2D_TABLE_DWORD_YWORD");
unsigned char Get_IP_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_BYTE_2D_TABLE_DWORD_YWORD");
unsigned char Get_IP_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_BYTE_2D_TABLE_DWORD_YBYTE");
unsigned Get_IP_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_WORD_2D_TABLE_DWORD_YBYTE");

/* xb, yb: axis and table of bytes (else words). A byte axis compares the low
   byte of x only. The search is ip_find's, with the early returns of the
   assembly (faster here than ip_find's single exit). */
IP_INLINE unsigned ip2d(const struct ip2d *t, unsigned x, int xb, int yb)
{
    const unsigned xs = xb ? 1 : 2, ys = yb ? 1 : 2;
    const unsigned apag = t->axis_pag, dpag = t->data_pag;
    unsigned first = t->axis, d = t->data;
    unsigned p, a;

    if (xb)
        x &= 0xFF;
    p = first + xs * ip_rd(apag, first, xb);       /* the last breakpoint */
    first += xs;
    a = ip_rd(apag, p, xb);
    if (x < a) {
        if (x <= ip_rd(apag, first, xb))
            return ip_rd(dpag, d, yb);
        do {
            p -= xs;
            a = ip_rd(apag, p, xb);
        } while (x < a);
        if (x != a) {
            unsigned frac = _divu32((unsigned long)(x - a) << 16,
                                    ip_rd(apag, p + xs, xb) - a);
            d += IP_SCALE(p - first, xs, ys);
            return ip_lerp(ip_rd(dpag, d, yb), ip_rd(dpag, d + ys, yb), frac);
        }
    }
    return ip_rd(dpag, d + IP_SCALE(p - first, xs, ys), yb);
}

unsigned Get_IP_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
{
    return ip2d(t, x, 0, 0);
}

unsigned char Get_IP_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
{
    return ip2d(t, x, 0, 1);
}

unsigned char Get_IP_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
{
    return ip2d(t, x, 1, 1);
}

unsigned Get_IP_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
{
    return ip2d(t, x, 1, 0);
}
