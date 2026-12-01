/*
 * The in-use monitor performance ratio of the OBD rate-based monitors
 * (stuck_*.c, noise.c, rng.c, mecha.c, plaus_tia.c). Needs rt.h.
 */
#ifndef IUMPR_H
#define IUMPR_H

/* completions / conditions as a fraction in 1/2000H (that is 10000H / 8),
   rounded; FFFFh when it doesn't fit (no conditions included) */
static inline __attribute__((always_inline)) unsigned iumpr_rate(unsigned comp, unsigned cdn)
{
    unsigned long q = Div_U32_U16_Round32((unsigned long)comp << 16, cdn) >> 3;

    return q > 0xFFFF ? 0xFFFF : (unsigned)q;
}

#endif
