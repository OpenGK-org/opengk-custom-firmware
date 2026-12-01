/*
 * The roughness threshold adaptation in the NVM block: 4AAH-4BFH (the
 * adaptation tables from 0D070H/0D088H, the values from 0F816H, the flag
 * lv_iga_dif_max_er bit 0 at 4BEH), their xor_routine sum at 4C0H.
 * Replaces diag_s4aa.a66. NVM_Save_s4aa writes the flag and then the sum
 * from one word on the user stack, which the elevated write only records
 * (bl_exec_src_ptr); where the C keeps it may differ (compiler issue 36).
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void Restore_ER_Adapt(void) __asm__("RESTORE_ER_ADAPT");
void NVM_Save_s4aa(void) __asm__("NVM_SAVE_S4AA");
void Calc_ER_Thd_Adapt(void) __asm__("CALC_ER_THD_ADAPT");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define THD ((unsigned *)0xF818U)

void Restore_ER_Adapt(void)
{
    unsigned i;

    if (!TST(lv_conf_mis, 2) || (TST(lv_pl, 12) && conf_ad_rst != 0 && conf_ad_rst != 2) ||
        TST(can_fd58, 2) || NVM_U16(0x4C0) != nvm_sum(0x4AA, 0x16)) {
        Calc_ER_Thd_Adapt();
        return;
    }
    for (i = 1; i < 4; i++)
        THD[i] = NVM_U16(0x4B4 + 2 * i);
    ZS_U16(fac_thd_ad_er) = NVM_U16(0x4BC);
    _putbit(NVM_U8(0x4BE) != 0, lv_iga_dif_max_er, 0);
}

void NVM_Save_s4aa(void)
{
    volatile unsigned w;

    if (!TST(lv_conf_mis, 2))
        return;
    nvm_write(0x4AA, 0xD070, 4);
    nvm_write(0x4AE, 0xD088, 8);
    nvm_write(0x4B6, 0xF81A, 6);
    nvm_write(0x4BC, 0xF816, 2);
    w = TST(lv_iga_dif_max_er, 0);
    nvm_write(0x4BE, (unsigned)&w, 1);
    w = nvm_sum(0x4AA, 0x16);
    nvm_write(0x4C0, (unsigned)&w, 2);
}
