/*
 * Runtime: saturating add and clamping primitives, linear interpolation steps.
 *
 * Replaces rt_sat.a66 (the OEM's segment-0FH runtime). Each function computes
 * exactly what the assembly did, for every input, including the quirks its
 * callers have always seen; the names are the OEM ones and some don't say
 * what the function does, so each one documents it. Arguments are words:
 * the "8-bit" functions add the whole words, as the assembly did, and only
 * the low byte of their result counts (callers read RL4).
 */

#define FN(name, sym) name __asm__(sym)

/* signed 32-bit add, saturated to 7FFFFFFFh / 80000000h */
long FN(Sat_Add_S32(long a, long b), "SAT_ADD_S32");
long Sat_Add_S32(long a, long b)
{
    long r;
    if (__builtin_add_overflow(a, b, &r))
        return r < 0 ? 0x7FFFFFFFL : (long)0x80000000UL;
    return r;
}

/* signed 16-bit add, saturated to 7FFFh / 8000h */
int FN(Sat_Add_S16(int a, int b), "SAT_ADD_S16");
int Sat_Add_S16(int a, int b)
{
    int r;
    if (__builtin_add_overflow(a, b, &r))
        return r < 0 ? 0x7FFF : (int)0x8000;
    return r;
}

/* sign-extended bytes: the word sum, saturated to 7Fh / 80h when bits 8 and 7
   of it differ (signed 8-bit overflow) */
unsigned FN(Sat_Add_S8(unsigned a, unsigned b), "SAT_ADD_S8");
unsigned Sat_Add_S8(unsigned a, unsigned b)
{
    unsigned s = a + b;
    if ((s ^ (s >> 1)) & 0x80)
        return s & 0x80 ? 0x7F : 0x80;
    return s;
}

/* unsigned word a plus signed word b, clamped to 0..FFFFh. (The OEM name
   says S16; the assembly tests the carry against the sign of b.) */
unsigned FN(Sat_Add_S16_v2(unsigned a, int b), "SAT_ADD_S16_V2");
unsigned Sat_Add_S16_v2(unsigned a, int b)
{
    unsigned r;
    if (b < 0)
        return __builtin_sub_overflow(a, 0U - (unsigned)b, &r) ? 0 : r;
    return __builtin_add_overflow(a, (unsigned)b, &r) ? 0xFFFF : r;
}

/* the word sum clamped to 0..FFh: 0 when negative, FFh when bit 8 is set
   (only bit 8: 200h gives 00h) */
unsigned FN(Add_Clamp_U8(unsigned a, unsigned b), "ADD_CLAMP_U8");
unsigned Add_Clamp_U8(unsigned a, unsigned b)
{
    unsigned s = a + b;
    if ((int)s < 0)
        return 0;
    if (s & 0x100)
        return 0xFF;
    return s;
}

/* unsigned 16-bit a + b + c, FFFFh on a carry from either add */
unsigned FN(Sat_Add3_U16(unsigned a, unsigned b, unsigned c), "SAT_ADD3_U16");
unsigned Sat_Add3_U16(unsigned a, unsigned b, unsigned c)
{
    unsigned r;
    if (__builtin_add_overflow(a, b, &r) || __builtin_add_overflow(r, c, &r))
        return 0xFFFF;
    return r;
}

/* zero-extended bytes: the word sum, FFh when bit 8 is set */
unsigned FN(Sat_Add_U8(unsigned a, unsigned b), "SAT_ADD_U8");
unsigned Sat_Add_U8(unsigned a, unsigned b)
{
    unsigned s = a + b;
    return s & 0x100 ? 0xFF : s;
}

/* unsigned 16-bit add, saturated to FFFFh */
unsigned FN(Add_r12_r13_Return_r4(unsigned a, unsigned b), "ADD_R12_R13_RETURN_R4");
unsigned Add_r12_r13_Return_r4(unsigned a, unsigned b)
{
    unsigned r;
    return __builtin_add_overflow(a, b, &r) ? 0xFFFF : r;
}

/* unsigned 32-bit add, saturated to FFFFFFFFh */
unsigned long FN(Sat_Add_U32(unsigned long a, unsigned long b), "SAT_ADD_U32");
unsigned long Sat_Add_U32(unsigned long a, unsigned long b)
{
    unsigned long r;
    return __builtin_add_overflow(a, b, &r) ? 0xFFFFFFFFUL : r;
}

/* the word sum, or 7FFFh when it is less than b, compared signed (as the
   assembly does: CMP, JMPR cc_SLT) */
unsigned FN(Sat_Add_U16(unsigned a, unsigned b), "SAT_ADD_U16");
unsigned Sat_Add_U16(unsigned a, unsigned b)
{
    unsigned s = a + b;
    return (int)s < (int)b ? 0x7FFF : s;
}

/* x0 moved towards x1 by |x1 - x0| * frac / 10000h, rounded half up; a step
   that rounds to 0 but isn't 0 moves by 1 */
static unsigned step(unsigned d, unsigned frac)
{
    unsigned long p = (unsigned long)d * frac;
    unsigned hi = (unsigned)(p >> 16);
    if (p == 0)
        return 0;
    if (hi == 0)
        return 1;
    return hi + ((unsigned)p >> 15);
}

/* unsigned interpolation between x0 and x1 */
unsigned FN(Interp_U16(unsigned x0, unsigned x1, unsigned frac), "INTERP_U16");
unsigned Interp_U16(unsigned x0, unsigned x1, unsigned frac)
{
    if (x1 >= x0)
        return x0 + step(x1 - x0, frac);
    return x0 - step(x0 - x1, frac);
}

/* signed interpolation between x0 and x1 */
int FN(Interp_S16(int x0, int x1, unsigned frac), "INTERP_S16");
int Interp_S16(int x0, int x1, unsigned frac)
{
    if (x1 >= x0)
        return (int)((unsigned)x0 + step((unsigned)x1 - (unsigned)x0, frac));
    return (int)((unsigned)x0 - step((unsigned)x0 - (unsigned)x1, frac));
}

/* base moved towards y1:0000h by |y1 - high word of base| * frac (not
   rounded); with y1 equal to the high word, the low word becomes 8000h */
unsigned long FN(Interp_Lin_U32(unsigned long base, unsigned y1, unsigned frac),
                 "INTERP_LIN_U32");
unsigned long Interp_Lin_U32(unsigned long base, unsigned y1, unsigned frac)
{
    unsigned hi = (unsigned)(base >> 16);
    if (y1 > hi)
        return base + (unsigned long)(y1 - hi) * frac;
    if (y1 == hi)
        return (base & 0xFFFF0000UL) | 0x8000;
    return base - (unsigned long)(hi - y1) * frac;
}

/* the same with y1 and the high word of base compared signed */
unsigned long FN(Interp_Lin_S32(unsigned long base, int y1, unsigned frac),
                 "INTERP_LIN_S32");
unsigned long Interp_Lin_S32(unsigned long base, int y1, unsigned frac)
{
    int hi = (int)(base >> 16);
    if (y1 > hi)
        return base + (unsigned long)((unsigned)y1 - (unsigned)hi) * frac;
    if (y1 == hi)
        return (base & 0xFFFF0000UL) | 0x8000;
    return base - (unsigned long)((unsigned)hi - (unsigned)y1) * frac;
}
