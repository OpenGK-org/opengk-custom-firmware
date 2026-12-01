/*
 * Runtime: 3D table reads at a breakpoint of each axis (a map, not
 * interpolated).
 *
 * Replaces sys_xbyte.a66, sys_xbyte_2.a66 and sys_xword.a66. Callers pass a
 * descriptor in R12, as for the interpolating lookups of rt/rt_ip3d.c:
 *
 *     data offset, data page, axis 1 offset, axis 1 page, axis 2 offset, axis 2 page
 *
 * R13 goes with axis 1 (the rows), R14 with axis 2 (along a row of n2
 * values). The result is the value at the breakpoints at or below the inputs
 * (the first below an axis, the last above). The assembly pointed DPP0 at
 * the axis pages; the C reads with EXTP and leaves DPP0 alone. Callers read
 * R4 (RL4 from the byte tables).
 */
#include "../rt/ip.h"

struct ip3d {
    unsigned data, data_pag;
    unsigned ax1, ax1_pag;
    unsigned ax2, ax2_pag;
};

unsigned Get_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_BYTE_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_WORD_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_BYTE_3D_TABLE_DWORD_XWORD_YWORD");

/* bax: both axes of bytes; bd: table of bytes */
IP_INLINE unsigned rd3d(const struct ip3d *t, unsigned x, unsigned y, int bax, int bd)
{
    const unsigned s = bax ? 1 : 2, es = bd ? 1 : 2;
    unsigned n2 = ip_rd(t->ax2_pag, t->ax2, bax);
    unsigned i1 = ip_seek(t->ax1_pag, t->ax1, x, bax) / s;
    unsigned i2 = ip_seek(t->ax2_pag, t->ax2, y, bax) / s;

    return ip_rd(t->data_pag, t->data + (i1 * n2 + i2) * es, bd);
}

unsigned Get_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return rd3d(t, x, y, 1, 1);
}

unsigned Get_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return rd3d(t, x, y, 1, 0);
}

unsigned Get_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
{
    return rd3d(t, x, y, 0, 1);
}
