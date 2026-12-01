/*
 * The two amp adaptation reset flags (lv_amp_ad_rst bits 12/13) in the NVM
 * block at 5CEH/5CFH, their xor_routine sum at 5D0H. Replaces
 * diag_s5ce.a66. NVM_Save_s5ce writes the sum from a word on the user
 * stack, which the elevated write only records (bl_exec_src_ptr); where
 * the C keeps it may differ (compiler issue 36). Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s5ce(void) __asm__("NVM_RESTORE_S5CE");
void ClrBits_lv_amp_ad_rst_d76(void) __asm__("CLRBITS_LV_AMP_AD_RST_D76");
void NVM_Save_s5ce(void) __asm__("NVM_SAVE_S5CE");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void NVM_Restore_s5ce(void)
{
    if (TST(lv_pl, 12) || TST(can_fd58, 2) || NVM_U16(0x5D0) != nvm_sum(0x5CE, 2)) {
        ClrBits_lv_amp_ad_rst_d76();
        return;
    }
    _putbit(NVM_U8(0x5CE) != 0, lv_amp_ad_rst, 12);
    _putbit(NVM_U8(0x5CF) != 0, lv_amp_ad_rst, 13);
}

void ClrBits_lv_amp_ad_rst_d76(void)
{
    _putbit(0, lv_amp_ad_rst, 13);
    _putbit(0, lv_amp_ad_rst, 12);
}

void NVM_Save_s5ce(void)
{
    volatile unsigned sum;

    nvm_write(0x5CE, 0xC385, 1);
    nvm_write(0x5CF, 0xC386, 1);
    sum = nvm_sum(0x5CE, 2);
    nvm_write(0x5D0, (unsigned)&sum, 2);
}
