/*
 * The stop coolant temperature tco_stop in the NVM block at 62FH (with
 * toil_stop at 62EH, their xor_routine sum at 630H). Replaces
 * diag_s62eb.a66. NVM_Save_s62eb writes the sum from a word on the user
 * stack, which the elevated write only records (bl_exec_src_ptr); the C's
 * word is 2 bytes deeper than the assembly's [R0] (compiler issue 36).
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s62eb(void) __asm__("NVM_RESTORE_S62EB");
void NVM_Save_s62eb(void) __asm__("NVM_SAVE_S62EB");
void Set_TCO_Stop(void) __asm__("SET_TCO_STOP");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void NVM_Restore_s62eb(void)
{
    if ((TST(lv_pl, 12) && conf_ad_rst != 0 && conf_ad_rst != 2) || TST(can_fd58, 2) ||
        NVM_U16(0x630) != nvm_sum(0x62E, 2)) {
        tco_stop = 0;
        return;
    }
    tco_stop = NVM_U8(0x62F);
}

void NVM_Save_s62eb(void)
{
    volatile unsigned sum;

    nvm_write(0x62F, 0xF4AA, 1);
    sum = nvm_sum(0x62E, 2);
    nvm_write(0x630, (unsigned)&sum, 2);
}

void Set_TCO_Stop(void)
{
    tco_stop = tco;
}
