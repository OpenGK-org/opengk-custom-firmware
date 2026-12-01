/*
 * Runtime: what the 2D and 3D table lookups (rt_ip2d.c, rt_ip3d.c) share.
 *
 * Tables and axes are given as page offset and page, as in the descriptors,
 * and read with EXTP (_far pointers built with _mkfp). An axis starts with
 * its breakpoint count n, then n ascending breakpoints, bytes or words.
 */
#ifndef RT_IP_H
#define RT_IP_H

#include <c166.h>

#define IP_INLINE static inline __attribute__((always_inline))

/* axis offset k (a multiple of the breakpoint size s) as a table offset,
   values of size e */
#define IP_SCALE(k, s, e)  ((s) == (e) ? (k) : (s) < (e) ? (k) * 2 : (k) / 2)

/* the byte or word at page offset off of page pag */
IP_INLINE unsigned ip_rd(unsigned pag, unsigned off, int byte)
{
    if (byte)
        return *(const unsigned char _far *)_mkfp(off, pag);
    return *(const unsigned _far *)_mkfp(off, pag);
}

/* y0 moved towards y1 by |y1 - y0| * frac / 10000H, rounded half up */
IP_INLINE unsigned ip_lerp(unsigned y0, unsigned y1, unsigned frac)
{
    unsigned long p;
    if (y1 >= y0) {
        p = (unsigned long)(y1 - y0) * frac;
        return y0 + (unsigned)((p + 0x8000U) >> 16);
    }
    p = (unsigned long)(y0 - y1) * frac;
    return y0 - (unsigned)((p + 0x8000U) >> 16);
}

/* Where x lies on the axis at off: the offset of its breakpoint from the
   first one (a multiple of the breakpoint size), and in *frac how far it is
   towards the next, in 1/10000H. Below the first breakpoint: the first, from
   the last one on: the last, on a breakpoint: that one, all with *frac 0.
   A byte axis compares the low byte of x only. */
IP_INLINE unsigned ip_find(unsigned pag, unsigned off, unsigned x, int byte,
                           unsigned *frac)
{
    const unsigned s = byte ? 1 : 2;
    unsigned first = off + s, p = off + s * ip_rd(pag, off, byte), a;

    *frac = 0;
    if (byte)
        x &= 0xFF;
    a = ip_rd(pag, p, byte);
    if (x < a) {
        if (x <= ip_rd(pag, first, byte))
            return 0;
        do {
            p -= s;
            a = ip_rd(pag, p, byte);
        } while (x < a);
        if (x != a)
            *frac = _divu32((unsigned long)(x - a) << 16,
                            ip_rd(pag, p + s, byte) - a);
    }
    return p - first;
}

/* ip_find without the fraction (sys_axis.c, sys_far.c): the offset of the
   breakpoint at or below x from the first one; the first when x is below
   it, the last from it on. A byte axis compares the low byte of x only. */
IP_INLINE unsigned ip_seek(unsigned pag, unsigned off, unsigned x, int byte)
{
    const unsigned s = byte ? 1 : 2;
    unsigned first = off + s, p = off + s * ip_rd(pag, off, byte);

    if (byte)
        x &= 0xFF;
    if (x < ip_rd(pag, p, byte)) {
        if (x <= ip_rd(pag, first, byte))
            return 0;
        do
            p -= s;
        while (x < ip_rd(pag, p, byte));
    }
    return p - first;
}

/* The split lookups (rt_axis.c, rt_ip.c): an axis lookup leaves where its
   input lies in RAM, a table lookup reads it there. X is the axis along a
   row (with the row length, its breakpoint count), Y the one across rows
   and the axis of the 2D tables. Needs zone_syms.h. */
#define x_idx  ZS_U8(knk_idx_base)
#define x_n    ZS_U8(g_f518)
#define x_frac ZS_U16(g_f8c0)
#define y_idx  ZS_U8(ip_idx)
#define y_frac ZS_U16(ip_frac)

#endif
