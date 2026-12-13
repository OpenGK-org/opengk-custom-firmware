/*
 * The two amp adaptation reset flags (lv_amp_ad_rst bits 12/13) in the NVM
 * block at 5CEH/5CFH, their nvm_crc16 sum at 5D0H. Replaces
 * diag_s5ce.a66. NVM_Save_s5ce writes the sum from a word on the user
 * stack, which the flash write only records (flash_src); where
 * the C keeps it may differ from the assembly. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/diag/diag.h"
#include "bits.h"

void ClrBits_lv_amp_ad_rst(void) __asm__("CLRBITS_LV_AMP_AD_RST");

void NVM_Restore_s5ce(void)
{
    if (FLAG(lv_vb_off_act) || TST(lv_ecu_stat, 2) || NVM_U16(0x5D0) != nvm_sum(0x5CE, 2)) {
        ClrBits_lv_amp_ad_rst();
        return;
    }
    PUTFLAG(NVM_U8(0x5CE) != 0, lv_err_maf_plaus_det);
    PUTFLAG(NVM_U8(0x5CF) != 0, lv_err_tps_plaus_det);
}

void ClrBits_lv_amp_ad_rst(void)
{
    PUTFLAG(0, lv_err_tps_plaus_det);
    PUTFLAG(0, lv_err_maf_plaus_det);
}

void NVM_Save_s5ce(void)
{
    volatile unsigned sum;

    nvm_write(0x5CE, 0xC385, 1);
    nvm_write(0x5CF, 0xC386, 1);
    sum = nvm_sum(0x5CE, 2);
    nvm_write(0x5D0, (unsigned)&sum, 2);
}
