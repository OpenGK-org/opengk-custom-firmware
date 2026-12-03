/*
 * Small helpers: an absolute value without the -8000h guard, the DPP
 * register behind a 16-bit data address (R4: the offset in its page, R5:
 * the DPP's page), and the compiler's 32-bit multiply (R4:R5 by R10:R11,
 * the low 32 bits in R4:R5).
 *
 * Split from session.a66, which keeps call_to_RSW_from_prog_zone (the
 * bootloader's entry, Phase 4), Calc_Timer_Delta (its caller reads
 * R13-R15 afterwards) and Add32_Carry (its result in R10/R11). mul32 takes
 * its operands as c166_regparam; Read_DPP_Reg's two results are a long in
 * R4:R5. Callers read only those (tools/callers.py).
 */
#include <c166.h>

int Abs_S16_Simple(int a) __asm__("ABS_S16_SIMPLE");
unsigned long Read_DPP_Reg(unsigned a __attribute__((c166_regparam("R4")))) __asm__("READ_DPP_REG");
unsigned long mul32(unsigned long a __attribute__((c166_regparam("R4"))),
                    unsigned long b __attribute__((c166_regparam("R10")))) __asm__("MUL32");

int Abs_S16_Simple(int a)
{
    return a < 0 ? (int)(0U - (unsigned)a) : a;
}

unsigned long Read_DPP_Reg(unsigned a __attribute__((c166_regparam("R4"))))
{
    /* DPP0-DPP3 at 0FE00H-0FE06H */
    unsigned dpp = ((volatile unsigned *)0xFE00U)[a >> 14];

    return (unsigned long)dpp << 16 | (a & 0x3FFF);
}

unsigned long mul32(unsigned long a __attribute__((c166_regparam("R4"))),
                    unsigned long b __attribute__((c166_regparam("R10"))))
{
    return a * b;
}
