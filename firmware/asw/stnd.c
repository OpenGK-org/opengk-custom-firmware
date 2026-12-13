/*
 * The standard-conditions torque ratio (ratio_tqi_bas_max_stnd): the
 * pressure, ignition-efficiency (filtered and kept in the NVM block at
 * 5D8H, its nvm_crc16 sum at 5DAH) and intake-temperature terms.
 * Replaces stnd.a66. ratio_tqi_bas_max_stnd_2_inter and _3 are words (the
 * header declares bytes). NVM_Save_s5d8 writes the sum from a word on the
 * user stack, which the flash write only records (flash_src);
 * where the C keeps it may differ from the assembly. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/asw.h"
#include "bits.h"

#define r1 ratio_tqi_bas_max_stnd_1
#define r2 ratio_tqi_bas_max_stnd_2
#define r2_inter ZS_U16(ratio_tqi_bas_max_stnd_2_inter)
#define r3 ZS_U16(ratio_tqi_bas_max_stnd_3)

/* (x << 8) / d rounded, halved */
static unsigned ratio(unsigned x, unsigned d)
{
    return Div_U32_U16_Round((unsigned long)x << 8, d) >> 1;
}

void Calc_Ratio_TQI_Bas_Stnd(void)
{
    unsigned q;
    unsigned char d;

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4))
        return;
    q = ratio(amp, c_amp_ratio_tqi_bas_max_stnd);
    r1 = q > 0xFF ? 0xFF : (unsigned char)q;
    d = (unsigned char)Sat_Sub_U8(iga_ref, iga_bas);
    ZS_U8(iga_dif_ref_bas) = d;
    eff_iga_bas = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_ipm_eff_iga_3__near), d);
    q = ratio(eff_iga_bas_cor, eff_iga_bas);
    r2_inter = q > 0xFF ? 0xFF : (q & 0xFF);
    if (tco > c_tco_min_ratio_tqi_bas_max_stnd && n_32 > c_n_min_ratio_tqi_bas_max_stnd &&
        n_32 < c_n_max_ratio_tqi_bas_max_stnd && maf_hb > c_maf_min_ratio_tqi_bas_max_stnd &&
        maf_hb < c_maf_max_ratio_tqi_bas_max_stnd)
        r2 = Interp_U16(r2, r2_inter << 8, c_crlc_ratio_tqi_bas_max_stnd);
    if (tia > c_tia_ratio_tqi_bas_max_stnd)
        r3 = ratio((unsigned)c_tia_ratio_tqi_bas_max_stnd + 300, Sat_Add_U16_FFFF(tia, 300));
    else
        r3 = 0x80;
    ratio_tqi_bas_max_stnd = (unsigned char)Clamp_U16_v2(
        (unsigned char)((unsigned long)Mul_Q15_Sat(r1, r2) * r3 >> 7),
        c_ratio_tqi_bas_max_stnd_min, c_ratio_tqi_bas_max_stnd_max);
}

void Calc_Ratio_TQI_Max_Stnd(void)
{
    r2_inter = 0x80;
    r1 = 0x80;
    ratio_tqi_bas_max_stnd = 0x80;
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(lv_ecu_stat, 2) ||
        NVM_U16(0x5DA) != nvm_sum(0x5D8, 2)) {
        Set_ratio_tqi_bas_max_stnd_2();
        return;
    }
    r2 = NVM_U16(0x5D8);
}

void Set_ratio_tqi_bas_max_stnd_2(void)
{
    r2 = 0x8000;
}

void NVM_Save_s5d8(void)
{
    volatile unsigned sum;

    nvm_write(0x5D8, 0xCD70, 2);
    sum = nvm_sum(0x5D8, 2);
    nvm_write(0x5DA, (unsigned)&sum, 2);
}

void Set_tqi_av_ems(void)
{
    tqi_av_ems = 0;
}
