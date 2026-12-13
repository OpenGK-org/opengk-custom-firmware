/*
 * Exhaust temperature hysteresis and the minimum ignition angle for exhaust
 * protection. Replaces teg_min.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/teg/teg.h"
#include "bits.h"

#define PL_ACTIVE   BIT(4)      /* lv_pl */
#define DIAG_ACTIVE BIT(11)     /* lv_cdn_diag_maf_dif_ch_int */

/* the curves (descriptors in page 28H) */
#define IP_IGA_DIF_MIN_TEG_BAS IP2D(ip2d_iga_dif_min_teg__near)    /* over teg_dyn_hys */
#define IP_EFF_IGA_MIN_TEG     IP2D(ip2d_ipm_eff_iga_2__near)    /* over iga_dif_min_teg */

void Reset_iga_min_teg(void)
{
    iga_min_teg = 0;
    iga_dif_min_teg = 0xFF;
    iga_dif_min_teg_bas = 0xFF;
    teg_dyn_hys = 0;
}

/* teg_dyn_hys follows teg_dyn; once it is above c_teg_max_iga it is
   teg_dyn plus a hysteresis, at most 7FF0h (compared unsigned) */
void Calc_TEG_Dyn_Hys(void)
{
    unsigned h;

    if ((lv_pl & PL_ACTIVE) || (lv_cdn_diag_maf_dif_ch_int & DIAG_ACTIVE))
        return;
    if ((unsigned)teg_dyn_hys > c_teg_max_iga) {
        h = teg_dyn + c_teg_max_iga_hys;
        teg_dyn_hys = (int)(h > 0x7FF0 ? 0x7FF0 : h);
    } else {
        teg_dyn_hys = (int)teg_dyn;
    }
    iga_dif_min_teg_bas = Get_IP_Byte_2D_Table_DWord_YWord(IP_IGA_DIF_MIN_TEG_BAS,
                                                           (unsigned)teg_dyn_hys);
}

void Calc_IGA_Min_TEG(void)
{
    unsigned char d;

    if (!(lv_ast & BIT(6)) || (lv_pl & PL_ACTIVE) ||
        (lv_cdn_diag_maf_dif_ch_int & DIAG_ACTIVE))
        return;
    d = iga_dif_min < iga_dif_min_teg_bas ? iga_dif_min : iga_dif_min_teg_bas;
    iga_dif_min_teg = d;
    iga_min_teg = (unsigned char)Sat_Sub_U8(iga_ref_cor, d);
    eff_iga_min_teg = Get_IP_Word_2D_Table_DWord_YByte(IP_EFF_IGA_MIN_TEG, iga_dif_min_teg);
}
