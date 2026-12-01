/*
 * The roughness adaptation memory (lamb_er_ad_mem at 57CH, er_ad_state at
 * 57EH, iga_er_ad_mem at 57FH of the NVM block, their xor_routine sum at
 * 580H). Replaces mem_s57c.a66. NVM_Save_s57c writes the sum from a word
 * on the user stack, which the elevated write only records
 * (bl_exec_src_ptr); where the C keeps it may differ (compiler issue 36).
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void Calc_ER_Adapt_Upd(void) __asm__("CALC_ER_ADAPT_UPD");
void Reset_iga_er_ad_mem_142(void) __asm__("RESET_IGA_ER_AD_MEM_142");
void NVM_Save_s57c(void) __asm__("NVM_SAVE_S57C");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Calc_ER_Adapt_Upd(void)
{
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        NVM_U16(0x580) != nvm_sum(0x57C, 4)) {
        Reset_iga_er_ad_mem_142();
        return;
    }
    iga_er_ad_mem = (signed char)NVM_U8(0x57F);
    lamb_er_ad_mem = (int)NVM_U16(0x57C);
    er_ad_state = NVM_U8(0x57E);
}

void Reset_iga_er_ad_mem_142(void)
{
    iga_er_ad_mem = 0;
    lamb_er_ad_mem = 0;
    er_ad_state = 0;
}

void NVM_Save_s57c(void)
{
    volatile unsigned sum;

    nvm_write(0x57F, 0xC280, 1);
    nvm_write(0x57C, 0xCA06, 2);
    nvm_write(0x57E, 0xC27F, 1);
    sum = nvm_sum(0x57C, 4);
    nvm_write(0x580, (unsigned)&sum, 2);
}
