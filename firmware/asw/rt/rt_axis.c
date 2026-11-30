/*
 * Runtime: axis lookups, the first half of a split table lookup.
 *
 * Replaces rt_axis.a66 and Get_IP_Word_Y_Axis of rt_ip.a66. Each function
 * finds where an input lies on one axis and leaves the result in RAM, where
 * the table lookups of rt_ip.c pick it up. Callers pass the axis as page offset in R12 and page in R13 (the
 * POF/PAG of a calibration axis), and the input in R14.
 *
 * An axis starts with its breakpoint count n, then n ascending breakpoints,
 * bytes or words. The result is the breakpoint's index (below the first
 * breakpoint the first, from the last one on the last) and how far the input
 * is towards the next breakpoint, in 1/10000H (0 outside the axis and on a
 * breakpoint). A byte axis compares the low byte of the input only.
 *
 *     Get_IP_Byte_X_Axis   byte axis   x_idx, x_n, x_frac
 *     Get_IP_Word_X_Axis   word axis   x_idx, x_n (its low byte), x_frac
 *     Get_IP_Byte_Y_Axis   byte axis   ip_idx, ip_frac
 *     Get_IP_Word_Y_Axis   word axis   ip_idx, ip_frac
 *
 * The assembly pointed DPP0 at the axis page and set it back to 24H; the C
 * reads with EXTP and leaves DPP0 alone. Every caller passes an offset below
 * 4000H, where both read the same bytes. No caller reads a register or the
 * flags the assembly left behind.
 */
#include "zone_syms.h"
#include "ip.h"

void Get_IP_Byte_X_Axis(unsigned off, unsigned pag, unsigned x)
    __asm__("GET_IP_BYTE_X_AXIS");
void Get_IP_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x)
    __asm__("GET_IP_BYTE_Y_AXIS");
void Get_IP_Word_X_Axis(unsigned off, unsigned pag, unsigned x)
    __asm__("GET_IP_WORD_X_AXIS");
void Get_IP_Word_Y_Axis(unsigned off, unsigned pag, unsigned x)
    __asm__("GET_IP_WORD_Y_AXIS");

/* where x lies on the axis: ip_find's search, the results stored at one exit
   (faster here than ip_find and the stores after it); y: the Y results, else
   the X ones with the count */
IP_INLINE void axis(unsigned off, unsigned pag, unsigned x, int byte, int y)
{
    const unsigned s = byte ? 1 : 2;
    const unsigned n = ip_rd(pag, off, byte);
    unsigned first = off + s, p = off + s * n, a, f = 0;

    if (byte)
        x &= 0xFF;
    a = ip_rd(pag, p, byte);
    if (x < a) {
        if (x <= ip_rd(pag, first, byte)) {
            p = first;
            goto out;
        }
        do {
            p -= s;
            a = ip_rd(pag, p, byte);
        } while (x < a);
        if (x != a)
            f = _divu32((unsigned long)(x - a) << 16, ip_rd(pag, p + s, byte) - a);
    }
out:
    if (y) {
        y_idx = (p - first) / s;
        y_frac = f;
    } else {
        x_idx = (p - first) / s;
        x_n = n;
        x_frac = f;
    }
}

void Get_IP_Byte_X_Axis(unsigned off, unsigned pag, unsigned x)
{
    axis(off, pag, x, 1, 0);
}

void Get_IP_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x)
{
    axis(off, pag, x, 1, 1);
}

void Get_IP_Word_X_Axis(unsigned off, unsigned pag, unsigned x)
{
    axis(off, pag, x, 0, 0);
}

void Get_IP_Word_Y_Axis(unsigned off, unsigned pag, unsigned x)
{
    axis(off, pag, x, 0, 1);
}
