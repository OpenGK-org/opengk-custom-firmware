/*
 * Start injection: the start time tipr (warm restart or cold start
 * factor, the coolant constant, the battery and altitude corrections),
 * its injection window soi/eoi, and the IVVT fuel correction. Replaces
 * tipr_rest.a66. The coolant axis set first serves all the coolant maps.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TI_St_Rest(void) __asm__("CALC_TI_ST_REST");
void Calc_TI_Cor_IVVT(void) __asm__("CALC_TI_COR_IVVT");
unsigned char Lookup_Alti_Cor_MMV(void) __asm__("LOOKUP_ALTI_COR_MMV");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define alti ZS_U8(lv_ti_f50d)
#define trim ZS_U16(lv_maf_trim)

void Calc_TI_St_Rest(void)
{
    unsigned fac, cst;
    int soi;

    alti = Lookup_Alti_Cor_MMV();
    Get_IP_Byte_Y_Axis(CAL_AT(sstm_tkw_1_5), tco);
    if (tco_rest < 0xFF && (unsigned char)sub_r12_13_ret_r4(tco_rest, c_tco_dif_max_rest) <= tco) {
        /* a warm restart: the coolant hardly cooled since the stop */
        _putbit(1, trim, 5);
        fac = (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_ti_st_rest__tco)) << 8;
    } else {
        _putbit(0, trim, 5);
        if (c_t_min_ecu_rest == 0 || !TST(trim, 6)) {
            fac = 0xFFFF;
        } else {
            if (ZS_U16(lv_ti_f94e) == 0) {
                ZS_U16(lv_ti_f94e) = c_t_min_ecu_rest;
                _putbit(1, trim, 2);
                pwl_dly_ctr++;
            }
            fac = (unsigned)(TST(lv_conf_mis, 10)
                                 ? Get_IP_Byte_2D_Table(CAL_AT(ip_tipr_fac_st_es_at__tco))
                                 : Get_IP_Byte_2D_Table(CAL_AT(ip_tipr_fac_st_es__tco))) << 8;
        }
    }
    cst = TST(lv_conf_mis, 10) ? Get_IP_Word_2D_Table(CAL_AT(ip_tipr_cst_at__tco))
                               : Get_IP_Word_2D_Table(CAL_AT(ip_tipr_cst__tco));
    tipr = Read_MulDiv_MD(Mul_Q15_Sat(Mul_U16_Hi(cst, fac), (unsigned)ti_as_0_ << 8), alti);
    tipr_bas = (unsigned long)tipr > 0x15553UL ? 0xFFFF
                                               : (unsigned)((unsigned long)tipr * 0x6000U >> 15);
    eoi_tipr = Get_IP_Byte_2D_Table(CAL_AT(ip_eoi_tipr__tco));

    Get_IP_Byte_Y_Axis(CAL_AT(sst_n_kf_ebw_st), 0);
    Get_IP_Word_X_Axis(CAL_AT(sst_ti_kf_ebw_st), tipr);
    soi = (int)Get_IP_Byte_3D_Table(CAL_AT(ip_soi_st__n__ti_mv)) - soi_as;
    if (soi < 1)
        soi = 1;
    else if (soi > 100)
        soi = 100;
    soi_tipr = (unsigned char)soi;      /* the assembly's later clamps to 0-255 and 0 -> 1 hold */
}

void Calc_TI_Cor_IVVT(void)
{
    unsigned char ofs, f;

    if (ZS_U16(state_ivvt) != 2) {
        ti_cor_ivvt = 0;
        return;
    }
    Get_IP_Word_Y_Axis(CAL_AT(ldpm_n_2_3), n_C93C);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_1_3), maf_word);
    ofs = (unsigned char)(Get_IP_Byte_3D_Table(CAL_AT(ip_ti_ofs_ivvt__n__maf)) + 0x80);
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_vo_ratio), vo_ratio);
    f = Get_IP_Byte_2D_Table(CAL_AT(ip_ti_fac_ivvt__vo_ratio));
    ti_cor_ivvt = (signed char)Clamp_S16_3arg(
        (signed char)Mul_S8_Q7_Sat((unsigned)(int)(signed char)ofs, f), -64, 64);
}
