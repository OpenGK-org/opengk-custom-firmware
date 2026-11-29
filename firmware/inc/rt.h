/*
 * The segment-0FH runtime (asw/rt/), for C callers. The names are the OEM ones;
 * what each function computes is documented at its definition (rt_sat.c).
 * The "8-bit" functions return a word of which only the low byte is defined.
 */
#ifndef RT_H
#define RT_H

long Sat_Add_S32(long a, long b) __asm__("SAT_ADD_S32");
int Sat_Add_S16(int a, int b) __asm__("SAT_ADD_S16");
unsigned Sat_Add_S8(unsigned a, unsigned b) __asm__("SAT_ADD_S8");
unsigned Sat_Add_S16_v2(unsigned a, int b) __asm__("SAT_ADD_S16_V2");
unsigned Add_Clamp_U8(unsigned a, unsigned b) __asm__("ADD_CLAMP_U8");
unsigned Sat_Add3_U16(unsigned a, unsigned b, unsigned c) __asm__("SAT_ADD3_U16");
unsigned Sat_Add_U8(unsigned a, unsigned b) __asm__("SAT_ADD_U8");
unsigned Add_r12_r13_Return_r4(unsigned a, unsigned b) __asm__("ADD_R12_R13_RETURN_R4");
unsigned long Sat_Add_U32(unsigned long a, unsigned long b) __asm__("SAT_ADD_U32");
unsigned Sat_Add_U16(unsigned a, unsigned b) __asm__("SAT_ADD_U16");
unsigned Interp_U16(unsigned x0, unsigned x1, unsigned frac) __asm__("INTERP_U16");
int Interp_S16(int x0, int x1, unsigned frac) __asm__("INTERP_S16");
unsigned long Interp_Lin_U32(unsigned long base, unsigned y1, unsigned frac) __asm__("INTERP_LIN_U32");
unsigned long Interp_Lin_S32(unsigned long base, int y1, unsigned frac) __asm__("INTERP_LIN_S32");

#endif
