/*
 * Runtime: fixed-point division helpers (rounding, saturating).
 *
 * Replaces sys_div.a66 (the OEM's segment-0FH runtime). Each function computes
 * what the assembly did for every input; the names are the OEM ones. All
 * callers read R4 only (RL4 from Div_Ratio_U8_Sat), not the flags or MDL/MDH
 * (tools/callers.py).
 *
 * The assembly divides with DIVL/DIVLU and takes the overflow from V and the
 * remainder from MDH. C has neither: the overflow is tested before dividing
 * (a 32/16 unsigned quotient fits in 16 bits when the high word is below the
 * divisor), and the remainder comes from the quotient (compiler issue 23).
 */

#include <c166.h>
#include "rt.h"

#define RT_INLINE static inline __attribute__((always_inline))

/* the remainder r of a division by d rounds the quotient up: r >= d - r */
RT_INLINE int round_up(unsigned d, unsigned r)
{
    return d - r <= r;
}

/* the 16-bit remainder of n / d, given the quotient q */
RT_INLINE unsigned rem(unsigned long n, unsigned d, unsigned q)
{
    return (unsigned)n - q * d;
}

/* a * b / (d:c), truncated, with the assembly's one correction step: a 32/32
   division. With d = 0: a * b / c, FFFFh when it doesn't fit in 16 bits.
   Otherwise the dividend and divisor are shifted right until the divisor's
   high word is in 16 bits (PRIOR), divided once, and the quotient is lowered
   by 1 when q * (d:c) exceeds a * b; that product is formed as the assembly
   does, without the high word of q * d. */
unsigned MulDiv_U16(unsigned a, unsigned b, unsigned c, unsigned d)
{
    unsigned long p = (unsigned long)a * b, qc;
    unsigned hi = (unsigned)(p >> 16), lo = (unsigned)p;
    unsigned long n;
    unsigned dv, q, t, s;

    if (d == 0) {
        if (c <= hi)
            return 0xFFFF;
        return _divu32(p, c);
    }
    if (d & 0x8000U) {
        n = hi;
        dv = d;
    } else {
        /* s is 1..15. p >> (16 - s) in words: a 32-bit shift by a variable
           count calls ___lshrsi3 (compiler issue 24) */
        s = _prior(d);
        n = (unsigned long)(hi >> (16 - s)) << 16 | (hi << s | lo >> (16 - s));
        dv = d << s | c >> (16 - s);
    }
    q = _divu32(n, dv);
    qc = (unsigned long)q * c;
    /* two ifs: as one || the conditions become a 0/1 value (issue 27) */
    if (__builtin_add_overflow(q * d, (unsigned)(qc >> 16), &t))
        return q - 1;
    if (t > hi || (t == hi && (unsigned)qc > lo))
        return q - 1;
    return q;
}

/* m * 10000H / b rounded half up, or sat when the quotient doesn't fit in
   15 bits (rounding can still reach 8000h) */
RT_INLINE unsigned q16_round(unsigned m, unsigned b, unsigned sat)
{
    unsigned long n = (unsigned long)m << 16;
    unsigned t;

    if (m >= b)
        return sat;
    t = _divu32(n, b);
    if (t & 0x8000U)
        return sat;
    return t + round_up(b, rem(n, b, t));
}

/* a * 10000H / b for signed a and unsigned b, rounded half away from zero;
   7FFFh / 8000h (by the sign of a) when the quotient doesn't fit in 15 bits.
   (Rounding can still give 8000h for a positive a, as in the assembly.)
   One path per sign, as in the assembly: 40 % fewer instructions than
   negating at the end. */
int Div_Q16_Round(int a, unsigned b)
{
    if (a < 0)
        return (int)(0U - q16_round(0U - (unsigned)a, b, 0x8000U));
    return (int)q16_round((unsigned)a, b, 0x7FFFU);
}

/* signed (hi:lo) / d, rounded half away from zero; 7FFFh / 8000h (by the
   signs) when it doesn't fit in 16 bits or rounds out of them. Divided as
   magnitudes: one DIVLU, whose overflow is easier to test before than
   DIVL's. */
int Div_S32_S16_Round(long x, int d)
{
    int neg = (x < 0) != (d < 0);
    unsigned long ux = x < 0 ? 0UL - (unsigned long)x : (unsigned long)x;
    unsigned ud = d < 0 ? 0U - (unsigned)d : (unsigned)d;
    unsigned q = neg ? 0x8000U : 0x7FFFU, t;

    if (ud > (unsigned)(ux >> 16)) {
        t = _divu32(ux, ud);
        if (t < q)
            q = t + round_up(ud, rem(ux, ud, t));
    }
    return (int)(neg ? 0U - q : q);
}

/* a * 10000H / b, rounded half up (FFFFh rounds to 0); FFFFh when the
   quotient doesn't fit in 16 bits */
unsigned Div_Frac_U16_Q16(unsigned a, unsigned b)
{
    unsigned long n = (unsigned long)a << 16;
    unsigned q;

    if (a >= b)
        return 0xFFFF;
    q = _divu32(n, b);
    return q + round_up(b, rem(n, b, q));
}

/* a * b / c, rounded half up; FFFFh when it doesn't fit in 16 bits */
unsigned multipied_r12_r13_UGT_r14_rets_r4(unsigned a, unsigned b, unsigned c)
{
    unsigned long p = (unsigned long)a * b;
    unsigned q;

    if (c <= (unsigned)(p >> 16))
        return 0xFFFF;
    q = _divu32(p, c);
    if (round_up(c, rem(p, c, q)) && __builtin_add_overflow(q, 1U, &q))
        return 0xFFFF;
    return q;
}

/* m / b rounded half up, or sat when b is 0 */
RT_INLINE unsigned div_round(unsigned m, unsigned b, unsigned sat)
{
    unsigned t;

    if (b == 0)
        return sat;
    t = m / b;
    return t + round_up(b, m - t * b);
}

/* signed a / unsigned b, rounded half away from zero; 7FFFh / 8000h (by the
   sign of a) when b is 0. One path per sign, as Div_Q16_Round. */
int Div_S16_Round_Sat(int a, unsigned b)
{
    if (a < 0)
        return (int)(0U - div_round(0U - (unsigned)a, b, 0x8000U));
    return (int)div_round((unsigned)a, b, 0x7FFFU);
}

/* a * 100H / b, rounded half up, as a byte: FFh when it doesn't fit (or b is
   0). The result is in RL4. */
unsigned Div_Ratio_U8_Sat(unsigned a, unsigned b)
{
    unsigned q;

    if (a >= b)
        return 0xFF;
    q = _divu32((unsigned long)a << 16, b);
    /* q / 100H rounded; past FFh exactly when q + 80h carries. (Not
       __builtin_add_overflow: compiler issue 26.) */
    if (q >= 0xFF80U)
        return 0xFF;
    return (q + 0x80U) >> 8;
}

/* (hi:lo) / d, rounded half up; FFFFh when it doesn't fit in 16 bits */
unsigned Div_U32_U16_Round(unsigned long n, unsigned d)
{
    unsigned q;

    if (d <= (unsigned)(n >> 16))
        return 0xFFFF;
    q = _divu32(n, d);
    if (round_up(d, rem(n, d, q)) && __builtin_add_overflow(q, 1U, &q))
        return 0xFFFF;
    return q;
}
