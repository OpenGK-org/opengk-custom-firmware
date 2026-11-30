/*
 * Runtime: fixed-point multiply/divide, clamp, min/max, ramp and saturation
 * primitives.
 *
 * Replaces sys_mul.a66 (the OEM's segment-0FH runtime). Each function computes
 * what the assembly did for every input, quirks included; the names are the
 * OEM ones and many don't say what the function does (MulDiv_S16_PSW
 * multiplies, Read_MulDiv_MD reads no MD), so each one documents it. Callers
 * read R4 (R4:R5 from the long ones) and nothing else, no flags, no MDL/MDH
 * (tools/callers.py); "RL4" below marks the functions whose callers read RL4
 * only, where the assembly leaves RH4 undefined.
 *
 * "Product" is the 32-bit product of two words, unsigned unless said; a
 * "magnitude" is a word negated when its bit 15 is set (8000h stays 8000h).
 * The assembly takes overflows from V; the C tests them before dividing
 * (quotient and remainder share one DIVLU, as in the assembly). Shift counts
 * use their low 4 bits, as SHL/SHR do.
 */

#include <c166.h>
#include "rt.h"

#define RT_INLINE static inline __attribute__((always_inline))

typedef unsigned long ul;

RT_INLINE unsigned mag(int a)
{
    return a < 0 ? 0U - (unsigned)a : (unsigned)a;
}

/* the remainder r of a division by d rounds the quotient up: r >= d - r */
RT_INLINE int round_up(unsigned d, unsigned r)
{
    return d - r <= r;
}

/* m * b / c rounded half up, wrapping to 0 from FFFFh; 8000h (bit 15 set)
   when the quotient doesn't fit in 16 bits or c is 0 */
RT_INLINE unsigned muldiv_round(unsigned m, unsigned b, unsigned c)
{
    ul p = (ul)m * b;
    unsigned q;

    if (c <= (unsigned)(p >> 16))
        return 0x8000U;
    q = _divu32(p, c);
    return q + round_up(c, _modu32(p, c));
}

/* t as a signed result for a negative (neg) or positive operand: -t, or
   8000h / 7FFFh when bit 15 of t is set */
RT_INLINE int sat15(int neg, unsigned t)
{
    if (neg)
        return t & 0x8000U ? (int)0x8000 : (int)(0U - t);
    return t & 0x8000U ? 0x7FFF : (int)t;
}

/* Most signed functions below compute on the magnitude, then negate or
   saturate. Written as one path per sign (f(-a) in one branch, f(a) in the
   other), as the assembly is: smaller and faster than taking the magnitude
   once and choosing at the end (8 % fewer instructions, Mul_S16_Q9_Sat). */
#define BY_SIGN(a, f) ((a) < 0 ? sat15(1, f(0U - (unsigned)(a))) : sat15(0, f((unsigned)(a))))

/* x >> s for s in 0..15, x = hi:lo, the low word */
RT_INLINE unsigned shr_lo(unsigned hi, unsigned lo, unsigned s)
{
    return (unsigned)(((ul)hi << 16 | lo) >> s);
}

/* sign(a) * sign(c) * |a| * b / |c|, rounded half away from zero; 7FFFh /
   8000h (by that sign) when it doesn't fit in 15 bits. c = 0: 7FFFh, or
   8000h when a is negative and b isn't 0. */
int MulDiv_S16_c(int a, unsigned b, int c)
{
    if (c == 0)
        return b != 0 && a < 0 ? (int)0x8000 : 0x7FFF;
    return sat15((a < 0) != (c < 0), muldiv_round(mag(a), b, mag(c)));
}

/* a * b / c for unsigned a and c and signed b, rounded half away from zero;
   7FFFh / 8000h (by the sign of b) when it doesn't fit in 15 bits. c = 0:
   7FFFh, or 8000h when b is negative and a isn't 0. */
int MulDiv_Round_S16(unsigned a, int b, unsigned c)
{
#define F(m) muldiv_round(a, m, c)
    if (c == 0)
        return a != 0 && b < 0 ? (int)0x8000 : 0x7FFF;
    return BY_SIGN(b, F);
#undef F
}

/* n / d with a 32-bit quotient, rounded half up; FFFFFFFFh when d is 0 or
   rounding carries out of 32 bits */
unsigned long Div_U32_U16_Round32(unsigned long n, unsigned d)
{
    unsigned hi = (unsigned)(n >> 16), lo = (unsigned)n, qh, ql;

    if (d == 0)
        return 0xFFFFFFFFUL;
    qh = hi / d;
    n = (ul)(hi % d) << 16 | lo;
    ql = _divu32(n, d);
    /* incremented in words: compiler issue 28 */
    if (round_up(d, _modu32(n, d)) && ++ql == 0 && ++qh == 0)
        return 0xFFFFFFFFUL;
    return (ul)qh << 16 | ql;
}

/* a limited on one side by lim: at most lim when lim >= 0, at least lim
   when lim < 0 */
int Clamp_S16_SignedLimit(int a, int lim)
{
    if (lim < 0)
        return a >= lim ? a : lim;
    return a > lim ? lim : a;
}

unsigned Min_U16(unsigned a, unsigned b)
{
    return a <= b ? a : b;
}

/* v clamped to lo..hi, signed; hi wins when lo > hi (Clamp_S16_3arg is the
   same function) */
static int clamp_s16(int v, int lo, int hi)
{
    if (v >= hi)
        return hi;
    if (v < lo)
        return lo;
    return v;
}
int Clamp_S16(int v, int lo, int hi) __attribute__((alias("clamp_s16")));

/* a, or b - step when b is more than step above a (no move when b <= a) */
unsigned Ramp_Down_U16(unsigned a, unsigned b, unsigned step)
{
    if (b > a && b - a > step)
        return b - step;
    return a;
}

/* b moved towards a by step, signed; a once it is within step (the
   distance compared unsigned) */
int Ramp_Toward_S16(int a, int b, unsigned step)
{
    if (a > b)
        return (unsigned)a - (unsigned)b <= step ? a : (int)((unsigned)b + step);
    if (a < b)
        return (unsigned)b - (unsigned)a <= step ? a : (int)((unsigned)b - step);
    return a;
}

/* v clamped to lo..hi, unsigned; hi wins when lo > hi (Clamp_U16_v2 is the
   same function) */
static unsigned clamp_u16(unsigned v, unsigned lo, unsigned hi)
{
    if (v >= hi)
        return hi;
    if (v < lo)
        return lo;
    return v;
}
unsigned Clamp_U16(unsigned v, unsigned lo, unsigned hi) __attribute__((alias("clamp_u16")));

unsigned Max_U16(unsigned a, unsigned b)
{
    return a > b ? a : b;
}

int Min_S16(int a, int b)
{
    return a <= b ? a : b;
}

int Clamp_S16_3arg(int v, int lo, int hi) __attribute__((alias("clamp_s16")));
unsigned Clamp_U16_v2(unsigned v, unsigned lo, unsigned hi) __attribute__((alias("clamp_u16")));

/* Ramp_Toward_S16, unsigned */
unsigned Ramp_Toward_U16(unsigned a, unsigned b, unsigned step)
{
    if (a > b)
        return a - b <= step ? a : b + step;
    if (a < b)
        return b - a <= step ? a : b - step;
    return a;
}

int Max_S16(int a, int b)
{
    return a <= b ? b : a;
}

/* sign(a) * (|a| * b >> 7), of which bits 0-15 are kept; 7FFFh / 8000h
   when bit 15 of them is set */
int Mul_S16_Q9_Sat(int a, unsigned b)
{
#define F(m) (unsigned)((ul)(m) * b >> 7)
    return BY_SIGN(a, F);
#undef F
}

/* RL4: b moved towards a by (a - b) * c / 20H (low word of the product):
   up when the signs of a - b and c agree, FFh past a byte; else down, 0
   below 0 */
unsigned Ramp_S16_Q5(unsigned a, unsigned b, unsigned c)
{
    unsigned d = a - b, t, s;

    if (!((d ^ c) & 0x8000U)) {
        s = b + (d * c >> 5);
        return s & 0xFF00U ? s | 0xFF : s;
    }
    t = d * (0U - c) >> 5;
    s = b - t;
    return s & 0x8000U ? t & 0xFF00U : s;
}

/* RL4: bits 8-15 of the product of a and b, negated when bit 7 of a is set
   (and a negated first) */
unsigned SignByBit7_fe0f(unsigned a, unsigned b)
{
    if (a & 0x80)
        return 0U - (unsigned)((ul)(0U - a) * b >> 8);
    return (unsigned)((ul)a * b >> 8);
}

/* signed a * b / 4000H, truncated; 7FFFh / 8000h (by the signs of a and b)
   when it doesn't fit in 16 bits */
int Mul_Q14_Sat_S16(int a, int b)
{
    long q = (long)a * b / 0x4000L;

    /* not q > 7FFFh || q < -8000h: compiler issue 28 */
    if ((long)(int)q != q)
        return (a < 0) != (b < 0) ? (int)0x8000 : 0x7FFF;
    return (int)q;
}

/* sign(a) * |a| * b / c, truncated; 7FFFh / 8000h (by the sign of a) when
   it doesn't fit in 15 bits or c is 0 */
RT_INLINE unsigned muldiv(unsigned m, unsigned b, unsigned c)
{
    ul p = (ul)m * b;

    return c > (unsigned)(p >> 16) ? _divu32(p, c) : 0x8000U;
}

int MulDiv_S16_Sat(int a, unsigned b, unsigned c)
{
#define F(m) muldiv(m, b, c)
    return BY_SIGN(a, F);
#undef F
}

/* sign(a) * (|a| * b >> 15); 7FFFh / 8000h when that doesn't fit in 15
   bits */
int Mul_Q15_Sat_Signed(int a, unsigned b)
{
#define F(m) (unsigned)((ul)(m) * b >> 15)
    return BY_SIGN(a, F);
#undef F
}

/* the low word of a * b, shifted right 7; when bit 15 of it is set, the
   low word with its low byte FFh (the high word is not looked at) */
unsigned Mul_S16_Q7_Sat(unsigned a, unsigned b)
{
    unsigned lo = a * b;

    return lo & 0x8000U ? lo | 0xFF : lo >> 7;
}

/* bits 8-23 of the product of a and b */
unsigned Read_MulDiv_MD(unsigned a, unsigned b)
{
    return (unsigned)((ul)a * b >> 8);
}

/* signed a times unsigned b, 32 bits */
long Mul_S16_S32(int a, unsigned b)
{
    if (a < 0)
        return (long)(0UL - (ul)(0U - (unsigned)a) * b);
    return (long)((ul)(unsigned)a * b);
}

unsigned Mul_U16_Hi(unsigned a, unsigned b)
{
    return (unsigned)((ul)a * b >> 16);
}

/* signed a times unsigned b; 7FFFh / 8000h (by the sign of a) when the
   magnitude doesn't fit in 15 bits */
/* the product as 15 bits: 8000h (bit 15 set) when it doesn't fit. (Not
   p > 7FFFh: compiler issue 28.) */
RT_INLINE unsigned mul15(unsigned m, unsigned b)
{
    ul p = (ul)m * b;

    return (unsigned)(p >> 16) ? 0x8000U : (unsigned)p;
}

int Mul_S16_Sat16(int a, unsigned b)
{
#define F(m) mul15(m, b)
    return BY_SIGN(a, F);
#undef F
}

/* the product of a and b >> 15; FFFFh when bit 31 of the product is set
   (bit 30 is dropped) */
unsigned Mul_Q15_Sat(unsigned a, unsigned b)
{
    ul p = (ul)a * b;

    /* bit 31 tested in the high word: compiler issue 28 */
    if ((unsigned)(p >> 16) & 0x8000U)
        return 0xFFFF;
    return (unsigned)(p >> 15);
}

/* RL4: bits 8-15 of the product of a and b; FFh when it doesn't fit in 16
   bits */
unsigned Mul_U16_SatByte(unsigned a, unsigned b)
{
    ul p = (ul)a * b;

    return p > 0xFFFF ? 0xFF : (unsigned)p >> 8;
}

/* signed a * b >> 15 (bits 15-30): a positive product truncated, 7FFFh when
   bit 30 is set; a negative one rounded towards 0 */
int Mul_S16_Q15_Round(int a, int b)
{
    long p = (long)a * b;

    if (p >= 0)
        return p & 0x40000000L ? 0x7FFF : (int)(p >> 15);
    return (int)((unsigned)(p >> 15) + ((p & 0x7FFF) != 0));
}

/* the product of a and b >> s; FFFFh when that doesn't fit in 16 bits
   (Mul_Shift_U16_Sat is the same function; the assembly of this one also
   left the shifted high word in R5, which no caller reads) */
static unsigned mul_shift_u16_sat(unsigned a, unsigned b, unsigned s)
{
    ul p = (ul)a * b;
    unsigned hi = (unsigned)(p >> 16);

    s &= 15;
    if (hi >> s)
        return 0xFFFF;
    return shr_lo(hi, (unsigned)p, s);
}
unsigned Mul_Shift_U16_Sat32(unsigned a, unsigned b, unsigned s)
    __attribute__((alias("mul_shift_u16_sat")));

/* sign(a) * (|a| * b >> 16) (Mul_S16_Hi_EAA0 is the same function) */
static int mul_s16_hi(int a, unsigned b)
{
    if (a < 0)
        return (int)(0U - (unsigned)((ul)(0U - (unsigned)a) * b >> 16));
    return (int)((ul)(unsigned)a * b >> 16);
}
int Mul_S16_Hi(int a, unsigned b) __attribute__((alias("mul_s16_hi")));

/* signed a * b >> 8; 7FFFh / 8000h (by the sign) when the product doesn't
   fit in 24 bits */
int Mul_S16_Q23(int a, int b)
{
    long p = (long)a * b;
    int s = (int)(p >> 16) >> 7;    /* in 16 bits: compiler issue 28 */

    if (s == 0 || s == -1)
        return (int)(p >> 8);
    return p < 0 ? (int)0x8000 : 0x7FFF;
}

/* the product of a and b; FFFFh when it doesn't fit in 16 bits */
unsigned Mul_U16_Sat16(unsigned a, unsigned b)
{
    ul p = (ul)a * b;

    return p > 0xFFFF ? 0xFFFF : (unsigned)p;
}

/* signed x times unsigned c, 32 bits: 7FFFFFFFh / 80000000h (by the sign of
   x) when the magnitude doesn't fit in 31 bits. (The assembly kept the sign
   in PSW.USR0; no caller reads it.) */
long MulDiv_S16_PSW(long x, unsigned c)
{
    ul ux = x < 0 ? 0UL - (ul)x : (ul)x, ph, pl;
    unsigned h;

    ph = (ul)(unsigned)(ux >> 16) * c;
    if (ph >> 16)
        goto sat;
    pl = (ul)(unsigned)ux * c;
    if (__builtin_add_overflow((unsigned)ph, (unsigned)(pl >> 16), &h) || (h & 0x8000U))
        goto sat;
    pl = (ul)h << 16 | (unsigned)pl;
    return (long)(x < 0 ? 0UL - pl : pl);
sat:
    return x < 0 ? (long)0x80000000UL : 0x7FFFFFFFL;
}

/* RL4: bits 7-15 of the low word of a * b, negated when bit 7 of a is set
   (a negated first, as a word); 7Fh / 80h when bit 7 of the result is set */
unsigned Mul_S8_Q7_Sat(unsigned a, unsigned b)
{
    unsigned t;

    if (a & 0x80) {
        t = (0U - a) * b >> 7;
        return t & 0x80 ? (t & 0xFF00U) | 0x80 : 0U - t;
    }
    t = a * b >> 7;
    return t & 0x80 ? (t & 0xFF00U) | 0x7F : t;
}

/* RL4: bits 8-15 of the product of a and b */
unsigned Ret_Const_fe0f(unsigned a, unsigned b)
{
    return a * b >> 8;
}

/* signed a * b / c, truncated; 7FFFh / 8000h (by the signs of a and b, not
   c) when it doesn't fit in 16 bits or c is 0. Divided as magnitudes. */
int MulDiv_S16_Sat_v2(int a, int b, int c)
{
    long p = (long)a * b;
    ul up = p < 0 ? 0UL - (ul)p : (ul)p;
    unsigned uc = mag(c), q;
    int neg = (p < 0) != (c < 0);

    if (uc > (unsigned)(up >> 16)) {
        q = _divu32(up, uc);
        if (q <= (neg ? 0x8000U : 0x7FFFU))
            return (int)(neg ? 0U - q : q);
    }
    return (a < 0) != (b < 0) ? (int)0x8000 : 0x7FFF;
}

/* bits 8-23 of the product of a and b; FFFFh when it doesn't fit in 24
   bits */
unsigned Mul_Frac_U16_Sat(unsigned a, unsigned b)
{
    ul p = (ul)a * b;

    return p >> 24 ? 0xFFFF : (unsigned)(p >> 8);
}

int Mul_S16_Hi_EAA0(int a, unsigned b) __attribute__((alias("mul_s16_hi")));

/* Mul_Frac_U16_Sat(a, b << 1), the shift in 16 bits */
unsigned Mul_Frac_Sat_x2(unsigned a, unsigned b)
{
    ul p = (ul)a * (b << 1);

    return p >> 24 ? 0xFFFF : (unsigned)(p >> 8);
}

/* sign(a) * (|a| * b >> 8), bits 0-15 */
int Read_MD_Signed(int a, unsigned b)
{
    if (a < 0)
        return (int)(0U - (unsigned)((ul)(0U - (unsigned)a) * b >> 8));
    return (int)((ul)(unsigned)a * b >> 8);
}

/* x * c, unsigned 32 bits; FFFFFFFFh when it doesn't fit */
unsigned long MulAdd_U32_Sat(unsigned long x, unsigned c)
{
    ul ph = (ul)(unsigned)(x >> 16) * c, pl;
    unsigned h;

    if (ph >> 16)
        return 0xFFFFFFFFUL;
    pl = (ul)(unsigned)x * c;
    if (__builtin_add_overflow((unsigned)ph, (unsigned)(pl >> 16), &h))
        return 0xFFFFFFFFUL;
    return (ul)h << 16 | (unsigned)pl;
}

/* a * 8, saturated to 7FFFh / 8000h */
int Shl3_Sat_S16(int a)
{
    if (a < -0x1000)
        return (int)0x8000;
    if (a >= 0x1000)
        return 0x7FFF;
    return (int)((unsigned)a << 3);
}

/* RL4: the index of the largest of the n words at p (the last one of equal
   largest ones); n = 0 counts as 10000H */
unsigned ArgMax_U16_Arr(const unsigned *p, unsigned n)
{
    const unsigned *q = p, *best = p;
    unsigned max = 0;

    do {
        if (*q >= max) {
            max = *q;
            best = q;
        }
        q++;
    } while (--n);
    return (unsigned)(best - p);
}

unsigned Mul_Shift_U16_Sat(unsigned a, unsigned b, unsigned s)
    __attribute__((alias("mul_shift_u16_sat")));

int Max0_S16(int a)
{
    return a < 0 ? 0 : a;
}

/* x >> s, unsigned */
unsigned long Lsr_U32(unsigned long x, unsigned s)
{
    return x >> (s & 15);
}

/* sign(a) * (|a| * b >> s); 7FFFh / 8000h (by the sign of a) when that
   doesn't fit in 15 bits */
RT_INLINE unsigned mul_shift(unsigned m, unsigned b, unsigned s)
{
    ul p = (ul)m * b;
    unsigned hi = (unsigned)(p >> 16);

    return hi >> s ? 0x8000U : shr_lo(hi, (unsigned)p, s);
}

int Mul_Shift_S16(int a, unsigned b, unsigned s)
{
#define F(m) mul_shift(m, b, s)
    s &= 15;
    return BY_SIGN(a, F);
#undef F
}

/* hi:lo saturated to a signed word, 7FFFh / 8000h (by the sign of hi) */
int Sat_Sel_S16(unsigned lo, unsigned hi)
{
    if (hi == (unsigned)((int)lo >> 15))
        return (int)lo;
    return hi & 0x8000U ? (int)0x8000 : 0x7FFF;
}

/* hi:lo saturated to an unsigned word: FFFFh above it, 0 when negative */
unsigned Sat_U16_IfOvf(unsigned lo, unsigned hi)
{
    if (hi)
        return hi & 0x8000U ? 0 : 0xFFFF;
    return lo;
}

unsigned Abs_S16(int a)
{
    return mag(a);
}

/* a, or FFFFh when b isn't 0 */
unsigned Sel_Ovf_U16(unsigned a, unsigned b)
{
    return b ? 0xFFFF : a;
}

/* a saturated to a signed byte: 7Fh / 80h outside -80h..7Fh */
unsigned Sat_S8(int a)
{
    if (a > 0x7F)
        return 0x7F;
    if (a < -0x80)
        return 0x80;
    return (unsigned)a;
}

/* x >> s; FFFFh when that doesn't fit in 16 bits. (With s = 0 the
   assembly also gave FFFFh when the caller's R3 wasn't 0; its one caller,
   in crank.a66, uses s = 0 only for a nonzero high word.) */
unsigned Lsr_U32_Ovf(unsigned long x, unsigned s)
{
    unsigned hi = (unsigned)(x >> 16);

    s &= 15;
    if (hi >> s)
        return 0xFFFF;
    return shr_lo(hi, (unsigned)x, s);
}

/* a * 40H, saturated to 7FFFh / 8000h */
int Shl6_Sat_S16(int a)
{
    if (a < -0x200 || a >= 0x200)
        return a < 0 ? (int)0x8000 : 0x7FFF;
    return (int)((unsigned)a << 6);
}

/* RL4: a, or FFh when a doesn't fit in a byte */
unsigned Sat_HiByte_ff(unsigned a)
{
    return a & 0xFF00U ? a | 0xFF : a;
}

/* x >> s, signed */
long Asr_S32(long x, unsigned s)
{
    return x >> (s & 15);
}

int SatNeg_To_7fff(int a)
{
    return a < 0 ? 0x7FFF : a;
}

/* |a|, 7FFFh for -8000h */
int Abs_S16_Safe(int a)
{
    if (a >= 0)
        return a;
    return a == (int)0x8000 ? 0x7FFF : -a;
}

/* a - b; when the borrow and bit 15 of the difference disagree, 7FFFh (no
   borrow, bit 15 set) or 8000h (borrow, bit 15 clear). Not a signed
   saturating subtract: a and b are compared unsigned. */
unsigned Sat_Sub_S16_v2(unsigned a, unsigned b)
{
    unsigned r = a - b;

    if (r & 0x8000U)
        return a < b ? r : 0x7FFF;
    return a < b ? 0x8000 : r;
}

/* unsigned a minus signed b, clamped to 0..FFFFh */
unsigned Sub_Floor0_S16(unsigned a, unsigned b)
{
    if (b & 0x8000U)
        return a >= b ? 0xFFFF : a - b;
    return a < b ? 0 : a - b;
}

/* signed 16-bit subtract, saturated to 7FFFh / 8000h */
int Sat_Sub_S16(int a, int b)
{
    int r;

    if (__builtin_sub_overflow(a, b, &r))
        return r < 0 ? 0x7FFF : (int)0x8000;
    return r;
}

/* |a - b|, signed */
unsigned Abs_Diff_S16(int a, int b)
{
    unsigned r = (unsigned)a - (unsigned)b;

    return a > b ? r : 0U - r;
}

/* RL4: a - b, 0 when b > a */
unsigned sub_r12_13_ret_r4(unsigned a, unsigned b)
{
    return a < b ? 0 : a - b;
}

/* |a - b|, unsigned. (Not a < b ? b - a : a - b: compiler issue 30.) */
unsigned Abs_Diff_U16(unsigned a, unsigned b)
{
    unsigned r = a - b;

    if (a < b)
        r = 0U - r;
    return r;
}

/* a - b, 0 when b > a */
unsigned sub_r12_r13_rets_r4(unsigned a, unsigned b)
{
    return a < b ? 0 : a - b;
}

/* RL4: a - b for sign-extended bytes, 7Fh / 80h when bits 8 and 7 of the
   difference disagree */
unsigned Sat_Sub_S8(unsigned a, unsigned b)
{
    unsigned r = a - b;

    if ((r ^ r >> 1) & 0x80)
        return r & 0x100 ? 0x80 : 0x7F;
    return r;
}

/* a - b, negated when bit 15 of it is set */
unsigned subtract_r12_r13_negate_if_not_rets_r4(unsigned a, unsigned b)
{
    unsigned r = a - b;

    return r & 0x8000U ? 0U - r : r;
}

/* signed 32-bit subtract, saturated to 7FFFFFFFh / 80000000h */
long Sat_Sub_S32(long a, long b)
{
    long r;

    if (__builtin_sub_overflow(a, b, &r))
        return r < 0 ? 0x7FFFFFFFL : (long)0x80000000UL;
    return r;
}

/* a - b, or 8000h when that is (signed) above a */
int Sat_Sub_S16_Min(int a, int b)
{
    int r = (int)((unsigned)a - (unsigned)b);

    return a < r ? (int)0x8000 : r;
}
