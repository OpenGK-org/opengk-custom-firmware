/*
 * Base ignition angle, its correction and the minimum ignition angle
 * limits. Replaces iga_ext.a66.
 *
 * Angles are bytes (0-FFh); maps with an 80h offset. Sums are formed in
 * 16 bits (wrapping, as the assembly) and limited to 0-FFh. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_iga_bas_cor_a10(void) __asm__("SET_IGA_BAS_COR_A10");
void Calc_IGA_Bas_Cor(void) __asm__("CALC_IGA_BAS_COR");
void Init_IGA_Dif_Min_Ext(void) __asm__("INIT_IGA_DIF_MIN_EXT");
void Calc_IGA_Dif_Min_Ext_Lim(void) __asm__("CALC_IGA_DIF_MIN_EXT_LIM");
void Calc_IGA_Bas(void) __asm__("CALC_IGA_BAS");
void Reset_cVar1_bb2(void) __asm__("RESET_CVAR1_BB2");
void Calc_IGA_Min(void) __asm__("CALC_IGA_MIN");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define iga_c2de ZS_S8(lv_iga_c2de)
#define IGA_EXT_REQ ((const signed char *)0xF487U)   /* 4 bytes */

/* descriptors in page 28H */
#define IP_IGA_MIN      IP3D(0x499A)    /* over n_32, lv_iga_cc2b */
#define IP_IGA_MIN_TCO  IP3D(0x49A6)    /* over tco, vo */
#define IP_IGA_MIN_ST   IP2D(0x49B2)    /* over cycnr_st_ast */

/* v (a 16-bit sum) limited to 0-FFh */
static unsigned char clamp_u8(unsigned v)
{
    if ((int)v > 0xFF)
        return 0xFF;
    if ((int)v < 0)
        return 0;
    return (unsigned char)v;
}

void Set_iga_bas_cor_a10(void)
{
    iga_bas_cor = 0x3F;
}

/* the base angle with the knock, temperature, VVT and pressure corrections */
void Calc_IGA_Bas_Cor(void)
{
    if (!TST(lv_ast, 6))
        return;
    iga_bas_cor = clamp_u8((unsigned)iga_bas + (unsigned)(int)iga_tra_knk +
                           (unsigned)(int)iga_bas_temp_cor + (unsigned)(int)iga_bas_vvt_cor +
                           (unsigned)(int)iga_bas_amp_cor);
}

void Init_IGA_Dif_Min_Ext(void)
{
    iga_dif_min_ext_lim = 0xFF;
}

/* While an external limit applies (can_fd58 bit 9) and it is calibrated on
   or a fault is present: the retard allowed by the lowest of the four
   external requests (at most 7Fh), at least the torque-model retard.
   FFh (none) without a fault. */
void Calc_IGA_Dif_Min_Ext_Lim(void)
{
    signed char m;
    unsigned char k;
    unsigned r;

    if (!TST(can_fd58, 9))
        return;
    if (lc_iga_min_ext_lim_man == 0 && !TST(lv_dur_igc_0_err, 13) &&
        !TST(lv_dur_igc_0_err, 14) && !TST(lv_amp_ad_rst, 13) &&
        !TST(lv_amp_ad_rst, 12) && !TST(lv_err_tps_det, 5) &&
        !TST(lv_diag_trip_avl_ivvt, 4) && !TST(lv_ecu_err, 0)) {
        iga_dif_min_ext_lim = 0xFF;
        return;
    }
    m = 0x7F;
    for (k = 0; k < 4; k++)
        if (m >= IGA_EXT_REQ[k])
            m = IGA_EXT_REQ[k];
    r = Sub_Floor0_S16((unsigned char)sub_r12_13_ret_r4(iga_ref_cor, iga_bas_cor),
                       (unsigned)(int)m);
    iga_dif_min_ext_lim_max = r >= 0xFF ? 0xFF : (unsigned char)r;
    iga_dif_min_ext_lim = iga_dif_min_teg_bas > iga_dif_min_ext_lim_max
                              ? iga_dif_min_teg_bas : iga_dif_min_ext_lim_max;
}

/* the n/load map at the breakpoints of n_32 and lv_iga_cc2b */
static unsigned bas_map(unsigned off, unsigned pag)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__iga), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_hb__iga), ZS_U8(lv_iga_cc2b));
    return Get_IP_Byte_3D_Table(off, pag);
}

/* the base angle: the n/load map plus the mixture correction, plus the
   gear map in gear 1 (manual) or with lv_cam_err bit 7 and without
   abs_def bit 4 */
void Calc_IGA_Bas(void)
{
    unsigned a;

    if (!TST(lv_ast, 6))
        return;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_lamb_sp__iga), lamb_sp);
    a = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_bas_lamb__lamb_sp));
    a = bas_map(CAL_AT(ip_iga_bas__n_32__maf_hb)) + a - 0x80;
    if (gr_mt == 1 || (!TST(abs_def, 4) && TST(lv_cam_err, 7)))
        a = bas_map(CAL_AT(ip_iga_bas_gear__n_32__maf_hb)) + a - 0x80;
    iga_bas = clamp_u8(a);
}

void Reset_cVar1_bb2(void)
{
    iga_c2de = (signed char)(Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP_IGA_MIN_TCO, tco, vo) - 0x80);
}

/* The minimum angle map (with the temperature offset lv_iga_c2de), scaled
   by the start-cycle map, as the retard itself (lc_iga_min_rel) or from
   the reference angle; at most the external limit. iga_min is the
   reference minus it. */
void Calc_IGA_Min(void)
{
    unsigned a;

    if (!TST(lv_ast, 6))
        return;
    a = Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_IGA_MIN, n_32, ZS_U8(lv_iga_cc2b)) +
        (unsigned)(int)iga_c2de - 0x80;
    a = (unsigned)Mul_S16_Q9_Sat((int)a, Get_IP_Byte_2D_Table_DWord_YWord(IP_IGA_MIN_ST,
                                                                         cycnr_st_ast));
    if (lc_iga_min_rel != 0)
        iga_dif_min = clamp_u8(0U - a);
    else
        iga_dif_min = clamp_u8(iga_ref_cor - (a + 0x3F));
    if (iga_dif_min >= iga_dif_min_ext_lim)
        iga_dif_min = iga_dif_min_ext_lim;
    iga_min = (unsigned char)sub_r12_13_ret_r4(iga_ref_cor, iga_dif_min);
}
