/*
 * The roughness adaptation memory (lamb_er_ad_mem at 57CH, er_ad_state at
 * 57EH, iga_er_ad_mem at 57FH of the NVM block, their nvm_crc16 sum at
 * 580H). Replaces mem_s57c.a66. NVM_Save_s57c writes the sum from a word
 * on the user stack, which the flash write only records
 * (flash_src); where the C keeps it may differ from the assembly.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/mem/mem.h"
#include "bits.h"

void Calc_ER_Adapt_Upd(void)
{
    if ((FLAG(lv_vb_off_act) && conf_ad_rst != 0) || TST(lv_ecu_stat, 2) ||
        NVM_U16(0x580) != nvm_sum(0x57C, 4)) {
        Reset_iga_er_ad_mem();
        return;
    }
    iga_er_ad_mem = (signed char)NVM_U8(0x57F);
    lamb_er_ad_mem = (int)NVM_U16(0x57C);
    er_ad_state = NVM_U8(0x57E);
}

void Reset_iga_er_ad_mem(void)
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
