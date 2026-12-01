/*
 * Crank segment timing: the segment period (t_seg_av, 2/3 of the 32-bit
 * capture), the speed n_C93C/n_32 and the speed gradient n_grd. Replaces
 * crank.a66. The segment's table row is at 65EFH (page 28H, through DPP1).
 * The assembly's PRIOR is 16 - __builtin_clz here (compiler issue 37) and
 * its mul32 a long product. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Calc_N_Grd(void) __asm__("CALC_N_GRD");
void Tail_f0b7bc8_bf8(void) __asm__("TAIL_F0B7BC8_BF8");
void Calc_Seg_Timing(void) __asm__("CALC_SEG_TIMING");

#define SEG_T ((unsigned *)0xC940U)            /* per segment, 4 */
#define SEG_TAB ((const unsigned char *)0x65EFU)
#define tim_lo ZS_U16(crank_tim_16)
#define tim_hi ZS_U16(crank_tim_17)
#define t_sum ZS_U16(g_c948)
#define t_sum2 ZS_U16(g_c94a)

void Calc_N_Grd(void)
{
    unsigned i;

    n_32 = 0;
    n_C93C = 0;
    for (i = 0; i < 4; i++)
        SEG_T[i] = 0xFFFF;
    t_seg_av = 0xFFFF;
    t_sum2 = 0xFFFF;
    t_sum = 0xFFFF;
    ZS_U8(g_c24d) = 0;
    n_grd = 0;
}

void Tail_f0b7bc8_bf8(void)
{
    Calc_N_Grd();
}

void Calc_Seg_Timing(void)
{
    unsigned char s = ZS_U8(imob_f5d4);
    unsigned t, half;
    int d;

    seg_nr = s;
    ZS_U8(idx_knk_load_zone) = SEG_TAB[s];
    ZS_U8(ctr_cyl_knk) = SEG_TAB[s + 1];
    ZS_U8(g_c250) = SEG_TAB[s + 2];

    if (tim_hi != 0) {
        /* both scaled down until the period fits 16 bits */
        unsigned sh = 16 - __builtin_clz(tim_hi);
        unsigned p = Lsr_U32_Ovf((unsigned long)tim_hi << 16 | tim_lo, sh);

        n_C93C = Div_U32_U16_Round(Lsr_U32(0x0055D4A8UL, sh), p);
        t = 0xFFFF;
    } else {
        n_C93C = Div_U32_U16_Round(0x0055D4A8UL, tim_lo);
        t = tim_lo > 0xBFFF ? 0xFFFF : (unsigned)((unsigned long)tim_lo * 0xAAAAU >> 15);
    }
    SEG_T[seg_nr] = t;
    t_seg_av = t;
    n_32 = n_C93C < 0x1FE0 ? (unsigned char)(n_C93C >> 5) : 0xFF;

    ZS_U8(g_c24d) = (unsigned char)n_grd;
    t_sum = Add_r12_r13_Return_r4(t, SEG_T[ZS_U8(g_c250)]);
    t_sum2 = Add_r12_r13_Return_r4(SEG_T[ZS_U8(g_c250)], SEG_T[ZS_U8(ctr_cyl_knk)]);
    half = (t_sum >> 1) + (t_sum2 >> 1);
    d = (int)Sat_Sub_S16_v2(t_sum2, t_sum);
    n_grd = (signed char)Clamp_S16(
        MulDiv_Round_S16(Div_U32_U16_Round(Lsr_U32((unsigned long)Div_U32_U16_Round(0x055D4A80UL, t_sum)
                                                     * 0x5B8DU, 4),
                                           t_sum2),
                         d, half),
        -128, 127);
}
