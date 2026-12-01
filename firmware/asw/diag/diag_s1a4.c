/*
 * The altitude MAF factor maf_fac_alti_mmv in the NVM block at 1A4H, its
 * xor_routine sum at 1A6H. Replaces diag_s1a4.a66. NVM_Save_s1a4 writes
 * the sum from a word on the user stack, as the assembly did: the elevated
 * write only records the address (bl_exec_src_ptr) and the bootloader
 * copies later. The C's word is 4 bytes deeper than the assembly's [R0]
 * (it saves R6/R7 to keep two constants across the calls, compiler issue
 * 36); both lie below the stack pointer after the return. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s1a4(void) __asm__("NVM_RESTORE_S1A4");
void Set_maf_fac_alti_mmv_7a6(void) __asm__("SET_MAF_FAC_ALTI_MMV_7A6");
void NVM_Save_s1a4(void) __asm__("NVM_SAVE_S1A4");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void NVM_Restore_s1a4(void)
{
    if (TST(lv_pl, 12) || TST(can_fd58, 2) || NVM_U16(0x1A6) != nvm_sum(0x1A4, 2)) {
        Set_maf_fac_alti_mmv_7a6();
        return;
    }
    maf_fac_alti_mmv = NVM_U8(0x1A4);
}

void Set_maf_fac_alti_mmv_7a6(void)
{
    maf_fac_alti_mmv = 0x80;
}

void NVM_Save_s1a4(void)
{
    volatile unsigned sum;

    nvm_write(0x1A4, 0xC320, 1);
    sum = nvm_sum(0x1A4, 2);
    nvm_write(0x1A6, (unsigned)&sum, 2);
}
