/*
 * Charge reduction factors (A/T, driveability, A/C, correction over
 * temperature and pressure; 40h each is 1.0) and the battery voltage DTCs
 * (records 0D63AH low, 0D648H high). Replaces red.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_fac_ch_red_fd6(void) __asm__("RESET_FAC_CH_RED_FD6");
void Calc_Fac_CH_Red(void) __asm__("CALC_FAC_CH_RED");
void Diag_DTC_dd63a(void) __asm__("DIAG_DTC_DD63A");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define result ZS_U8(dtc_test_result)

void Reset_fac_ch_red_fd6(void)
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
    if ((unsigned char)sub_r12_13_ret_r4(x, c_fac_ch_red_lgrd) > min)
        return (unsigned char)sub_r12_13_ret_r4(x, c_fac_ch_red_lgrd);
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
        fac_ch_red_cor = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(0x4874), tia, amp);
    }
    a = Mul_U16_Sat16(fac_ch_red_dri, fac_ch_red_cor);
    b = Mul_U16_Sat16(fac_ch_red_acin, fac_ch_red_at);
    fac_ch_red = (unsigned char)Sat_HiByte_ff((unsigned)((unsigned long)a * b >> 16) >> 2);
}

void Diag_DTC_dd63a(void)
{
    if (!TST(can_fd58, 9) || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4) ||
        TST(lv_can_bus_off_err, 4) || vs <= c_vs_min_vb_diag)
        return;
    result = vb < c_vb_l_diag ? 2 : 0;
    DTC_Update_Debounced(0xD63A, 0x5AB0, c_abc_inc_vb, c_abc_max_vb);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 3);
    if (ZS_U8(diag_d644) & 0x20)
        ZS_U16(diag_f86e) &= 0xFFF7;
    result = vb > c_vb_h_diag ? 1 : 0;
    DTC_Update_Debounced(0xD648, 0x5AC6, c_abc_inc_vb, c_abc_max_vb);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 4);
    if (ZS_U8(diag_d652) & 0x20)
        ZS_U16(diag_f86e) &= 0xFFEF;
}
