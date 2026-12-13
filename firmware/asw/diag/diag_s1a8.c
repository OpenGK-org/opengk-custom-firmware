/*
 * The amp adaptation (amp_ad, ar_red_ad_add, ar_red_ad_fac at 1A8H-1ADH of
 * the NVM block, their nvm_crc16 sum at 1AEH). Replaces diag_s1a8.a66.
 * NVM_Save_s1a8 writes the sum from a word on the user stack, which the
 * flash write only records (flash_src); where the C keeps it may
 * differ from the assembly. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/ar/ar.h"
#include "asw/diag/diag.h"
#include "bits.h"

void NVM_Restore_s1a8(void)
{
    if ((FLAG(lv_vb_off_act) && conf_ad_rst != 0) || TST(lv_ecu_stat, 2) ||
        NVM_U16(0x1AE) != nvm_sum(0x1A8, 6)) {
        Call_Reset_amp_ad();
    } else {
        ZS_U16(amp_ad) = NVM_U16(0x1A8);
        ZS_U16(ar_red_ad_add) = NVM_U16(0x1AA);
        ZS_U16(ar_red_ad_fac) = NVM_U16(0x1AC);
    }
    Store_AR_Red_Ad_Prev();
}

void Call_Reset_amp_ad(void)
{
    Reset_amp_ad();
}

void NVM_Save_s1a8(void)
{
    volatile unsigned sum;

    Reset_ar_red_ad_add();
    nvm_write(0x1A8, 0xF728, 2);
    nvm_write(0x1AA, 0xF722, 2);
    nvm_write(0x1AC, 0xF724, 2);
    sum = nvm_sum(0x1A8, 6);
    nvm_write(0x1AE, (unsigned)&sum, 2);
}
