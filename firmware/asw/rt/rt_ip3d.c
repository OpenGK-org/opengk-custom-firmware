/*
 * Runtime: 3D table lookups (a map over two axes), linearly interpolated.
 *
 * Replaces rt_xword.a66, rt_xword_2.a66, rt_xword_3.a66, rt_xbyte.a66,
 * rt_xbyte_2.a66, rt_xbyte_3.a66 and rt_xbyte_4.a66, and the eighth variant
 * (byte table, word axes) that was in sys/sys_dword.a66. Callers pass a
 * descriptor in R12 and the inputs in R13 and R14. The descriptor gives the
 * table and the two axes as page offset and page:
 *
 *     data offset, data page, axis 1 offset, axis 1 page, axis 2 offset, axis 2 page
 *
 * R13 goes with axis 1 and R14 with axis 2. The OEM names call them the other
 * way round: in ..._XByte_YWord, X is axis 2 (R14), with byte breakpoints,
 * and Y is axis 1 (R13), with words. The table has n1 rows of n2 values, one
 * row per axis 1 breakpoint. Each input is placed on its axis as in the 2D
 * lookups (ip.h); the result is interpolated along axis 2 within the row or
 * two rows, then between the rows along axis 1, each step rounded half up.
 *
 * Two register leftovers of the assembly are kept, both in the byte-table
 * variants with a byte axis (only the low byte of that input is compared):
 *
 *   - with axis 1 of bytes and R13 on a breakpoint or outside the axis, the
 *     first value of the interpolation along axis 2 carries the high byte
 *     of R13 (every caller zero-extends R13 for these);
 *   - with axis 2 of bytes and R14 on a breakpoint or outside the axis, the
 *     second value of the interpolation along axis 1 carries the high byte
 *     of R14 (ti_cast passes vo, a word, there).
 *
 * The callers take the low byte of the result.
 *
 * Like the 2D lookups, the C reads with EXTP and leaves DPP0 alone, where the
 * assembly pointed DPP0 at each axis page during its search and then set it
 * back to 24H. All descriptors have offsets below 4000H.
 */
#include "ip.h"

struct ip3d {
    unsigned data, data_pag;
    unsigned ax1, ax1_pag;
    unsigned ax2, ax2_pag;
};

unsigned Get_IP_Word_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XWORD_YWORD");
unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XWORD_YBYTE");
unsigned Get_IP_Word_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XWORD_YBYTE");
unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_IP_Word_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XBYTE_YWORD");
unsigned Get_IP_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XBYTE_YWORD");
unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XWORD_YWORD");

/* b1, b2: axis 1 and 2 of bytes; bd: table of bytes (else words) */
IP_INLINE unsigned ip3d(const struct ip3d *t, unsigned x, unsigned y,
                        int b1, int b2, int bd)
{
    const unsigned s1 = b1 ? 1 : 2, s2 = b2 ? 1 : 2, es = bd ? 1 : 2;
    const unsigned dpag = t->data_pag;
    unsigned f1, f2, row, e, v, w;

    e = IP_SCALE(ip_find(t->ax1_pag, t->ax1, x, b1, &f1), s1, 1);
    row = ip_rd(t->ax2_pag, t->ax2, b2) * es;
    e = t->data + e * row;
    e += IP_SCALE(ip_find(t->ax2_pag, t->ax2, y, b2, &f2), s2, es);

    v = ip_rd(dpag, e, bd);
    if (f2) {
        if (bd && b1 && !f1)
            v |= x & 0xFF00;
        v = ip_lerp(v, ip_rd(dpag, e + es, bd), f2);
    }
    if (f1) {
        e += row;
        w = ip_rd(dpag, e, bd);
        if (f2)
            w = ip_lerp(w, ip_rd(dpag, e + es, bd), f2);
        else if (bd && b2)
            w |= y & 0xFF00;
        v = ip_lerp(v, w, f1);
    }
    return v;
}

unsigned Get_IP_Word_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 0, 0, 0);
}

unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 1, 0, 1);
}

unsigned Get_IP_Word_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 1, 0, 0);
}

unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 1, 1, 1);
}

unsigned Get_IP_Word_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 0, 1, 0);
}

unsigned Get_IP_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 1, 1, 0);
}

unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 0, 1, 1);
}

unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
{
    return ip3d(t, x, y, 0, 0, 1);
}
