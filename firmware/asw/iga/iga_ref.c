/*
 * The ignition reference angle and its temperature corrections. Replaces
 * iga_ref.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_iga_ref_cor_f66(void) __asm__("SET_IGA_REF_COR_F66");
void Calc_IGA_Ref_Cor(void) __asm__("CALC_IGA_REF_COR");
void Calc_IGA_TempFac(void) __asm__("CALC_IGA_TEMPFAC");
void Calc_IGA_Temp_Cor(void) __asm__("CALC_IGA_TEMP_COR");
void Calc_IGA_Ref(void) __asm__("CALC_IGA_REF");

#define BIT(n) (1U << (n))
#define maf_hb   ZS_U8(lv_iga_cc2b)
#define fac_ref  ZS_S8(lv_iga_c208)     /* temperature factors, offset 80H removed */
#define fac_bas  ZS_S8(lv_iga_c209)

/* clamped to 0..FFh */
static unsigned char clamp8(int v)
{
    return v > 0xFF ? 0xFF : v < 0 ? 0 : (unsigned char)v;
}

/* a signed byte times a signed byte factor as Q15 words, the high byte */
static signed char mul8(signed char a, signed char f)
{
    return (signed char)(Mul_S16_Q15_Round((int)((unsigned)(int)a << 8), (int)((unsigned)(int)f << 8)) >> 8);
}

void Set_iga_ref_cor_f66(void)
{
    iga_ref_cor = 0x3F;
}

/* after start (lv_ast bit 6): the reference angle plus its corrections */
void Calc_IGA_Ref_Cor(void)
{
    if (!(lv_ast & BIT(6)))
        return;
    iga_ref_cor = clamp8(iga_ref + ZS_S8(lv_lam_f494) + iga_ref_temp_cor + iga_ref_vvt_cor);
}

/* the temperature factors for the air and coolant temperatures */
void Calc_IGA_TempFac(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia__iga_temp_fac), tia);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_tco__iga_temp_fac), tco);
    fac_ref = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_ref_temp_fac__tia__tco)) - 0x80);
    fac_bas = (signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_bas_temp_fac__tia__tco)) - 0x80);
}

/* after start: the temperature corrections for the speed and load, scaled
   by the factors */
void Calc_IGA_Temp_Cor(void)
{
    if (!(lv_ast & BIT(6)))
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__iga_temp), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_hb__iga_temp), maf_hb);
    iga_ref_temp_cor = mul8((signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_ref_temp__n_32__maf_hb)) - 0x80),
                            fac_ref);
    iga_bas_temp_cor = mul8((signed char)(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_bas_temp__n_32__maf_hb)) - 0x80),
                            fac_bas);
}

/* after start: the reference angle for the speed and load plus the one for
   the lambda set point (offset 80H), clamped to a byte */
void Calc_IGA_Ref(void)
{
    unsigned char l;

    if (!(lv_ast & BIT(6)))
        return;
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_lamb_sp__iga), lamb_sp);
    l = Get_IP_Byte_2D_Table(CAL_AT(ip_iga_ref_lamb__lamb_sp));
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32__iga), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_hb__iga), maf_hb);
    iga_ref = clamp8(Get_IP_Byte_3D_Table(CAL_AT(ip_iga_ref__n_32__maf_hb)) + l - 0x80);
}
