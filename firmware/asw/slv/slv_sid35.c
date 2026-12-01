/*
 * The start ignition angle, the MAF and lambda set points, the IVVT trip
 * flag and KWP SID 35H (not supported). Replaces slv_sid35.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_IGA_ST_FF28(void) __asm__("CALC_IGA_ST_FF28");
void Calc_IGA_St(void) __asm__("CALC_IGA_ST");
void Set_lv_diag_trip_avl_ivvt(void) __asm__("SET_LV_DIAG_TRIP_AVL_IVVT");
void Calc_maf_sp(void) __asm__("CALC_MAF_SP");
void Calc_lamb_sp(void) __asm__("CALC_LAMB_SP");
void KWP_SID35_RequestUpload(void) __asm__("KWP_SID35_REQUESTUPLOAD");

#define BIT(n) (1U << (n))

/* the start ignition angle over the speed and the coolant temperature */
void Calc_IGA_ST_FF28(void)
{
    Get_IP_Word_Y_Axis(CAL_AT(sstm_n_2_5), n_C93C);
    Get_IP_Byte_X_Axis(CAL_AT(sstm_tkw_1_5), tco);
    iga_st = Get_IP_Byte_3D_Table(CAL_AT(ip_iga_st__n__tco_st));
}

/* the same at start only (lv_pl bit 4) */
void Calc_IGA_St(void)
{
    if (lv_pl & BIT(4))
        Calc_IGA_ST_FF28();
}

/* the IVVT diagnosis trip is available with the oil temperature above its
   minimum and the battery voltage between its limits (_putbit: compiler
   issue 33) */
void Set_lv_diag_trip_avl_ivvt(void)
{
    _putbit(toil > c_toil_min_cle_slv_ivvt && vb > c_vb_min_cle_slv_ivvt && vb < c_vb_max_cle_slv_ivvt,
            lv_diag_trip_avl_ivvt, 14);
}

void Calc_maf_sp(void)
{
    maf_sp = maf_sp_tqi;
}

/* the lambda set point: 40H / ti_fac_cor as a fraction, at most 7FFFh;
   400H during the diagnosis (lv_cdn_diag_maf_dif_ch_int bit 11) */
void Calc_lamb_sp(void)
{
    unsigned v;

    if (lv_cdn_diag_maf_dif_ch_int & BIT(11)) {
        lamb_sp = 0x400;
    } else {
        v = Div_Frac_U16_Q16(0x40, ti_fac_cor);
        lamb_sp = v > 0x7FFF ? 0x7FFF : v;
    }
    ZS_U16(lamb_sp_z) = lamb_sp;
}

/* KWP SID 35H, request upload: "service not supported" (NRC 11H) */
void KWP_SID35_RequestUpload(void)
{
    ZS_U8(kwp_nrc) = 0x11;
}
