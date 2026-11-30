/*
 * Runtime: table lookups, the second half of a split table lookup.
 *
 * Replaces rt_ip.a66 (but Get_IP_Word_Y_Axis, which is in rt_axis.c). An axis
 * lookup (rt_axis.c) has left where its input lies in RAM; these read the
 * table at it and interpolate. Callers pass the table as page offset in R12
 * and page in R13.
 *
 * A 2D table has a value per Y breakpoint: y_idx, y_frac. A 3D table is row
 * after row, a row per Y breakpoint and x_n values per row, one per X
 * breakpoint: x_idx, x_frac across, y_idx, y_frac down. A lookup interpolates
 * along the row first (in both rows when y_frac is not 0), then between the
 * rows, each step rounded half up (ip_lerp); a fraction of 0 reads no
 * neighbour.
 *
 * Callers of the byte tables read RL4 only, and no caller reads the flags,
 * MDL/MDH or another register afterwards. The offsets are 16-bit and the
 * reads use EXTP, as in the assembly.
 */
#include "zone_syms.h"
#include "ip.h"

unsigned Get_IP_Word_2D_Table(unsigned off, unsigned pag)
    __asm__("GET_IP_WORD_2D_TABLE");
unsigned char Get_IP_Byte_2D_Table(unsigned off, unsigned pag)
    __asm__("GET_IP_BYTE_2D_TABLE");
unsigned Get_IP_Word_3D_Table(unsigned off, unsigned pag)
    __asm__("GET_IP_WORD_3D_TABLE");
unsigned char Get_IP_Byte_3D_Table(unsigned off, unsigned pag)
    __asm__("GET_IP_BYTE_3D_TABLE");

IP_INLINE unsigned tab2d(unsigned off, unsigned pag, int byte)
{
    const unsigned s = byte ? 1 : 2;
    unsigned d = off + s * y_idx, f = y_frac, v = ip_rd(pag, d, byte);

    if (f)
        v = ip_lerp(v, ip_rd(pag, d + s, byte), f);
    return v;
}

IP_INLINE unsigned tab3d(unsigned off, unsigned pag, int byte)
{
    const unsigned s = byte ? 1 : 2;
    unsigned n = x_n, xf = x_frac, yf, v, w;
    unsigned d = off + s * (x_idx + y_idx * n);

    v = ip_rd(pag, d, byte);
    if (xf)
        v = ip_lerp(v, ip_rd(pag, d + s, byte), xf);
    yf = y_frac;
    if (yf) {
        d += s * n;
        w = ip_rd(pag, d, byte);
        if (xf)
            w = ip_lerp(w, ip_rd(pag, d + s, byte), xf);
        v = ip_lerp(v, w, yf);
    }
    return v;
}

unsigned Get_IP_Word_2D_Table(unsigned off, unsigned pag)
{
    return tab2d(off, pag, 0);
}

unsigned char Get_IP_Byte_2D_Table(unsigned off, unsigned pag)
{
    return tab2d(off, pag, 1);
}

unsigned Get_IP_Word_3D_Table(unsigned off, unsigned pag)
{
    return tab3d(off, pag, 0);
}

unsigned char Get_IP_Byte_3D_Table(unsigned off, unsigned pag)
{
    return tab3d(off, pag, 1);
}
