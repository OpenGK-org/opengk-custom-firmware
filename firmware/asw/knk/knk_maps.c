/*
 * Knock: the maximum ignition factor over the coolant temperature, the
 * adaptation maps' step back toward the base (four maps of 60 bytes from
 * 0F395H, at most 80h), and saving the knock gains to the NVM block at
 * 5D2H (sum at 5D6H). Replaces knk_maps.a66. Store_Knks_Gain_NVM writes
 * the sum from a word on the user stack, which the elevated write only
 * records (bl_exec_src_ptr); where the C keeps it may differ (compiler
 * issue 36). Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Calc_Fac_IGA_Max_Knk(void) __asm__("CALC_FAC_IGA_MAX_KNK");
void Clamp_IGA_Knk_Maps(void) __asm__("CLAMP_IGA_KNK_MAPS");
void Store_Knks_Gain_NVM(void) __asm__("STORE_KNKS_GAIN_NVM");

void Calc_Fac_IGA_Max_Knk(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco__fac_iga_max_knk), tco);
    fac_iga_max_knk = Get_IP_Byte_2D_Table(CAL_AT(ip_fac_iga_max_knk__tco));
    _putbit(tco > c_tco_min_ad2_knk && tco < c_tco_max_ad2_knk, lv_cam_ad_avl_nvmy_ivvt, 12);
}

#define MAPS ((unsigned char *)0xF395U)    /* 4 maps of 3CH bytes */

void Clamp_IGA_Knk_Maps(void)
{
    unsigned i, m;

    for (i = 0; i < 0x3C; i++)
        for (m = 0; m < 4; m++) {
            unsigned char *p = &MAPS[m * 0x3C + i];

            *p += c_iga_ad1_inc_knk;
            if (*p > 0x80)
                *p = 0x80;
        }
}

void Store_Knks_Gain_NVM(void)
{
    volatile unsigned sum;

    nvm_write(0x5D2, 0xC304, 4);
    sum = nvm_sum(0x5D2, 4);
    nvm_write(0x5D6, (unsigned)&sum, 2);
}
