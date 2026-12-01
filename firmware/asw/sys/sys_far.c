/*
 * Runtime: paged table reads at the indices in RAM, and the byte Y axis
 * search.
 *
 * Replaces sys_far.a66. Tables and axes are given as page offset and page
 * and read with EXTP; the indices are the ones the axis searches leave in
 * RAM (rt/ip.h). Callers read RL4 from the byte reads, R4 from
 * Read_Word_Far and nothing from Get_Byte_Y_Axis (tools/callers.py).
 */

#include "zone_syms.h"
#include "../rt/ip.h"

unsigned Read_Byte_Far(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR");
unsigned Read_Byte_Far_Scaled(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR_SCALED");
unsigned Read_Word_Far(unsigned off, unsigned pag) __asm__("READ_WORD_FAR");
void Get_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_Y_AXIS");

/* RL4: the byte at y_idx in the byte table at off, pag */
unsigned Read_Byte_Far(unsigned off, unsigned pag)
{
    return ip_rd(pag, off + y_idx, 1);
}

/* RL4: the byte at y_idx * x_n + x_idx */
unsigned Read_Byte_Far_Scaled(unsigned off, unsigned pag)
{
    return ip_rd(pag, off + y_idx * x_n + x_idx, 1);
}

/* the word at y_idx */
unsigned Read_Word_Far(unsigned off, unsigned pag)
{
    return ip_rd(pag, off + 2 * y_idx, 0);
}

/* the index of the breakpoint of a byte axis at or below x (low byte) to
   y_idx */
void Get_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x)
{
    y_idx = ip_seek(pag, off, x, 1);
}
