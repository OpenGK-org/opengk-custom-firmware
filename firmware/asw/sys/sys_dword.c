/*
 * Runtime: 2D table reads at a breakpoint (a curve over one axis, not
 * interpolated).
 *
 * Replaces sys_dword.a66 (its 3D lookup went to rt/rt_ip3d.c). Callers pass
 * a descriptor in R12, as for the interpolating lookups of rt_ip2d.c:
 *
 *     data offset, data page, axis offset, axis page
 *
 * and the input in R13; the result is the table value of the breakpoint at
 * or below it (the first below the axis, the last above). The axis and the
 * table are each bytes or words ("Y" in the OEM names is the axis). The
 * assembly pointed DPP0 at the axis page for the search; the C reads with
 * EXTP and leaves DPP0 alone. Callers read R4 (RL4 from the byte tables).
 */
#include "../rt/ip.h"

struct ip2d {
    unsigned data, data_pag;
    unsigned axis, axis_pag;
};

unsigned Get_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_WORD_2D_TABLE_DWORD_YWORD");
unsigned Get_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_BYTE_2D_TABLE_DWORD_YWORD");
unsigned Get_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_WORD_2D_TABLE_DWORD_YBYTE");
unsigned Get_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_BYTE_2D_TABLE_DWORD_YBYTE");

/* bax: axis of bytes; bd: table of bytes */
IP_INLINE unsigned rd2d(const struct ip2d *t, unsigned x, int bax, int bd)
{
    /* (the descriptor pointer is spilled across the search: compiler issue
       22; reading its fields first spills more) */
    unsigned k = ip_seek(t->axis_pag, t->axis, x, bax);

    return ip_rd(t->data_pag, t->data + IP_SCALE(k, bax ? 1 : 2, bd ? 1 : 2), bd);
}

unsigned Get_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
{
    return rd2d(t, x, 0, 0);
}

unsigned Get_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
{
    return rd2d(t, x, 0, 1);
}

unsigned Get_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
{
    return rd2d(t, x, 1, 0);
}

unsigned Get_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
{
    return rd2d(t, x, 1, 1);
}
