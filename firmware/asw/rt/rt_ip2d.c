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
 * table with EXTP. The C reads both through _huge pointers and leaves DPP0
 * alone, so an interrupt in the middle no longer sees DPP0 pointing at a
 * table. Every descriptor in the firmware has offsets below 4000H (pages
 * 24H-26H, the calibration), where both read the same bytes.
 */
#include <c166.h>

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

/* A page and page offset as segment and segment offset. Offsets stay 16-bit
   (a table never crosses a segment), so index arithmetic is not 32-bit. */
#define SEG(pag)        ((pag) >> 2)
#define SOF(pag, off)   (((pag) << 14) | ((off) & 0x3FFF))

static inline __attribute__((always_inline))
unsigned rd(unsigned seg, unsigned sof, int byte)
{
    if (byte)
        return *(const unsigned char _huge *)_mkhp(sof, seg);
    return *(const unsigned _huge *)_mkhp(sof, seg);
}

/* y0 moved towards y1 by |y1 - y0| * frac / 10000H, rounded half up */
static inline __attribute__((always_inline))
unsigned lerp(unsigned y0, unsigned y1, unsigned frac)
{
    unsigned long p;
    if (y1 >= y0) {
        p = (unsigned long)(y1 - y0) * frac;
        return y0 + (unsigned)((p + 0x8000U) >> 16);
    }
    p = (unsigned long)(y0 - y1) * frac;
    return y0 - (unsigned)((p + 0x8000U) >> 16);
}

/* xb, yb: axis and table of bytes (else words). A byte axis compares the low
   byte of x only. */
static inline __attribute__((always_inline))
unsigned ip2d(const struct ip2d *t, unsigned x, int xb, int yb)
{
    const unsigned xs = xb ? 1 : 2, ys = yb ? 1 : 2;
    unsigned aseg = SEG(t->axis_pag), first = SOF(t->axis_pag, t->axis);
    unsigned dseg = SEG(t->data_pag), d = SOF(t->data_pag, t->data);
    unsigned p, a;

    if (xb)
        x &= 0xFF;
    p = first + xs * rd(aseg, first, xb);       /* the last breakpoint */
    first += xs;
    a = rd(aseg, p, xb);
    if (x < a) {
        if (x <= rd(aseg, first, xb))
            return rd(dseg, d, yb);
        do {
            p -= xs;
            a = rd(aseg, p, xb);
        } while (x < a);
        if (x != a) {
            unsigned frac = _divu32((unsigned long)(x - a) << 16,
                                    rd(aseg, p + xs, xb) - a);
            d += (p - first) / xs * ys;
            return lerp(rd(dseg, d, yb), rd(dseg, d + ys, yb), frac);
        }
    }
    return rd(dseg, d + (p - first) / xs * ys, yb);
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
