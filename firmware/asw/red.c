/*
 * Charge reduction factors (A/T, driveability, A/C, correction over
 * temperature and pressure; 40h each is 1.0). Replaces red.a66. (The
 * battery voltage DTCs were here: they are in vb.c now.) Callers read no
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

    if (FLAG(lv_ch)) {
        if (FLAG(lv_at)) {
            fac_ch_red_at = c_fac_ch_red_at;
            if (FLAG(lv_dri))
                fac_ch_red_dri = ramp_down(fac_ch_red_dri, c_fac_ch_red_dri);
        } else {
            fac_ch_red_at = 0x40;
        }
        if (FLAG(lv_im_rly_accout)) {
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
