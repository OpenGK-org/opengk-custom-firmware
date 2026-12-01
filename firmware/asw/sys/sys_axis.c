/*
 * Runtime: axis searches without a fraction, and the indexed table read.
 *
 * Replaces sys_axis.a66. The axis is given as page offset and page (every
 * caller passes a calibration axis as POF/PAG); the assembly switched DPP0
 * to its page for the search and back to 24H, the C reads with EXTP (as in
 * rt/) and leaves DPP0 alone. The index goes to RAM, as for the split
 * lookups of rt_axis.c (rt/ip.h names the variables); Read_Table_Indexed
 * reads the table entry they select. Callers read R4 from
 * Read_Table_Indexed and nothing from the searches (tools/callers.py).
 */

#include "zone_syms.h"
#include "../rt/ip.h"

void Get_Word_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_WORD_Y_AXIS");
unsigned Read_Table_Indexed(unsigned off, unsigned pag) __asm__("READ_TABLE_INDEXED");
void Get_Byte_X_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_X_AXIS");

/* the index of the breakpoint of a word axis at or below x to y_idx */
void Get_Word_Y_Axis(unsigned off, unsigned pag, unsigned x)
{
    y_idx = ip_seek(pag, off, x, 0) >> 1;
}

/* the word at y_idx * x_n + x_idx in the word table at off, pag */
unsigned Read_Table_Indexed(unsigned off, unsigned pag)
{
    return ip_rd(pag, off + 2 * (y_idx * x_n + x_idx), 0);
}

/* the same on a byte axis (low byte of x): the index to x_idx, the
   breakpoint count to x_n */
void Get_Byte_X_Axis(unsigned off, unsigned pag, unsigned x)
{
    x_idx = ip_seek(pag, off, x, 1);
    x_n = ip_rd(pag, off, 1);
}
