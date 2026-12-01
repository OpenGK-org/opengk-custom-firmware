/*
 * The valve overlap set point and the ignition corrections for it and for
 * the ambient pressure. Replaces vo.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_iga_bas_amp_cor_73a(void) __asm__("SET_IGA_BAS_AMP_COR_73A");
void Calc_iga_bas_amp_cor(void) __asm__("CALC_IGA_BAS_AMP_COR");
void Calc_VO_Sp(void) __asm__("CALC_VO_SP");

#define BIT(n) (1U << (n))

#define IP_IGA_AMP      IP3D(0x470C)    /* over n_32, amp */
#define IP_FAC_BAS_VVT  IP2D(0x4724)    /* over vo_ratio */
#define IP_IGA_BAS_VVT  IP3D(0x4718)    /* over n_32, lv_iga_cc2b */
#define IP_FAC_REF_VVT  IP2D(0x4738)
#define IP_IGA_REF_VVT  IP3D(0x472C)

void Set_iga_bas_amp_cor_73a(void)
{
    iga_bas_amp_cor = 0;
}

/* after start: the correction for the ambient pressure (offset 80H), 0
   unless lv_err_tps_det bit 6 */
void Calc_iga_bas_amp_cor(void)
{
    if (!(lv_ast & BIT(6)))
        return;
    iga_bas_amp_cor = (lv_err_tps_det & BIT(6))
                          ? (signed char)(Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP_IGA_AMP, n_32, amp) - 0x80)
                          : 0;
}

/* an ignition correction: its map (offset 80H) times the overlap factor
   (offset 8000H) / 400H, clamped to a signed byte */
static signed char vvt_cor(const struct ip3d *map, const struct ip2d *fac)
{
    int f = (int)(Get_IP_Word_2D_Table_DWord_YByte(fac, vo_ratio) - 0x8000U);
    int c = (signed char)(Get_IP_Byte_3D_Table_DWord_XByte_YByte(map, n_32, ZS_U8(lv_iga_cc2b)) - 0x80);
    int v = MulDiv_S16_Sat_v2(c, f, 0x400);

    return (signed char)(v > 0x7F ? 0x7F : v < -0x80 ? -0x80 : v);
}

/* Outside the diagnosis: the overlap at the initial cam positions and at
   the set point (from the speed and MAF map), at least c_vo_min; their
   ratio to the actual overlap (vo_iga) as 80H less (vo_iga - vo_sp) /
   (vo_ini - vo_sp) in 1/100H, at most FFh (80H while both are below
   the minimum); the two ignition corrections for it */
void Calc_VO_Sp(void)
{
    int base, r;

    if (lv_cdn_diag_maf_dif_ch_int & BIT(11))
        return;
    base = (int)(((unsigned)c_cam_op_in + c_cam_op_ex) >> 1) + 0xC8;
    vo_ini = base - c_cam_ini_in - c_cam_ini_ex;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_1_ivvt), n_C93C);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_ivvt_2_ivvt), maf_ivvt);
    vo_sp = base - Get_IP_Byte_3D_Table(CAL_AT(ip_cam_sp_tco_2_pl_ivvt_in)) - c_cam_ini_ex;
    if (vo_sp < c_vo_min && (int)ZS_U16(vo_iga) < c_vo_min) {
        vo_ratio = 0x80;
    } else {
        if (vo_sp < c_vo_min)
            vo_sp = c_vo_min;
        r = Div_S32_S16_Round((long)(int)(ZS_U16(vo_iga) - (unsigned)vo_sp) * 0x8000L,
                              (int)((unsigned)vo_ini - (unsigned)vo_sp)) >> 8;
        r = 0x80 - r;
        vo_ratio = (unsigned char)(r > 0xFF ? 0xFF : r);
    }
    iga_bas_vvt_cor = vvt_cor(IP_IGA_BAS_VVT, IP_FAC_BAS_VVT);
    ZS_S8(iga_ref_vvt_cor) = vvt_cor(IP_IGA_REF_VVT, IP_FAC_REF_VVT);
}
