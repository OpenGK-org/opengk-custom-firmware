/*
 * The amp adaptation (amp_ad, ar_red_ad_add, ar_red_ad_fac at 1A8H-1ADH of
 * the NVM block, their xor_routine sum at 1AEH). Replaces diag_s1a8.a66.
 * NVM_Save_s1a8 writes the sum from a word on the user stack, which the
 * elevated write only records (bl_exec_src_ptr); where the C keeps it may
 * differ (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s1a8(void) __asm__("NVM_RESTORE_S1A8");
void Tail_f0c400c_918(void) __asm__("TAIL_F0C400C_918");
void NVM_Save_s1a8(void) __asm__("NVM_SAVE_S1A8");
void Reset_Dcc92_06e(void) __asm__("RESET_DCC92_06E");
void Reset_amp_ad_00c(void) __asm__("RESET_AMP_AD_00C");
void Reset_ar_red_ad_add_048(void) __asm__("RESET_AR_RED_AD_ADD_048");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void NVM_Restore_s1a8(void)
{
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        NVM_U16(0x1AE) != nvm_sum(0x1A8, 6)) {
        Tail_f0c400c_918();
    } else {
        ZS_U16(amp_ad) = NVM_U16(0x1A8);
        ZS_U16(ar_red_ad_add) = NVM_U16(0x1AA);
        ZS_U16(ar_red_ad_fac) = NVM_U16(0x1AC);
    }
    Reset_Dcc92_06e();
}

void Tail_f0c400c_918(void)
{
    Reset_amp_ad_00c();
}

void NVM_Save_s1a8(void)
{
    volatile unsigned sum;

    Reset_ar_red_ad_add_048();
    nvm_write(0x1A8, 0xF728, 2);
    nvm_write(0x1AA, 0xF722, 2);
    nvm_write(0x1AC, 0xF724, 2);
    sum = nvm_sum(0x1A8, 6);
    nvm_write(0x1AE, (unsigned)&sum, 2);
}
