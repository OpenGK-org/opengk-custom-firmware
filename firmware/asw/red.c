/*
 * Charge reduction factors (A/T, driveability, A/C, correction over
 * temperature and pressure; 40h each is 1.0) and the battery voltage DTCs
 * (records 0D63AH low, 0D648H high). Replaces red.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "bits.h"

#define result ZS_U8(dtc_test_result)

void Reset_fac_ch_red(void)
{
    fac_ch_red = 0x40;
    fac_ch_red_at = 0x40;
    fac_ch_red_dri = 0x40;
    fac_ch_red_cor = 0x40;
    fac_ch_red_acin = 0x40;
}

/* x down by the gradient, not below min */
static unsigned char ramp_down(unsigned char x, unsigned char min)
{
    if ((unsigned char)Sat_Sub_U8(x, c_fac_ch_red_lgrd) > min)
        return (unsigned char)Sat_Sub_U8(x, c_fac_ch_red_lgrd);
    return min;
}

void Calc_Fac_CH_Red(void)
{
    unsigned a, b;

    if (TST(lv_ch, 3)) {
        if (TST(abs_def, 4)) {
            fac_ch_red_at = c_fac_ch_red_at;
            if (TST(abs_def, 2))
                fac_ch_red_dri = ramp_down(fac_ch_red_dri, c_fac_ch_red_dri);
        } else {
            fac_ch_red_at = 0x40;
        }
        if (TST(state_out_fault, 14)) {
            fac_ch_red_acin = ramp_down(fac_ch_red_acin, c_fac_ch_red_acin);
        } else if ((unsigned char)Sat_Add_U8(fac_ch_red_acin, c_fac_ch_red_lgrd) < 0x40) {
            fac_ch_red_acin = (unsigned char)Sat_Add_U8(fac_ch_red_acin, c_fac_ch_red_lgrd);
        } else {
            fac_ch_red_acin = 0x40;
        }
        fac_ch_red_cor = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(ip3d_fac_tq_add_cor_ch__near), tia, amp);
    }
    a = Mul_U16_Sat16(fac_ch_red_dri, fac_ch_red_cor);
    b = Mul_U16_Sat16(fac_ch_red_acin, fac_ch_red_at);
    fac_ch_red = (unsigned char)Sat_HiByte_ff((unsigned)((unsigned long)a * b >> 16) >> 2);
}

void Diag_DTC_VB(void)
{
    if (!TST(lv_ecu_stat, 9) || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4) ||
        TST(lv_can_bus_off_err, 4) || vs <= c_vs_min_vb_diag)
        return;
    result = vb < c_vb_l_diag ? 2 : 0;
    DTC_Update_Debounced(dtc_rec_vb_low__addr, DTC_DESC(DTC_ID_VB_LOW), c_abc_inc_vb, c_abc_max_vb);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 3);
    if (ZS_U8(dtc_done_vb_low) & 0x20)
        ZS_U16(dtc_ncpl_6_) &= 0xFFF7;
    result = vb > c_vb_h_diag ? 1 : 0;
    DTC_Update_Debounced(dtc_rec_vb_high__addr, DTC_DESC(DTC_ID_VB_HIGH), c_abc_inc_vb, c_abc_max_vb);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 4);
    if (ZS_U8(dtc_done_vb_high) & 0x20)
        ZS_U16(dtc_ncpl_6_) &= 0xFFEF;
}
