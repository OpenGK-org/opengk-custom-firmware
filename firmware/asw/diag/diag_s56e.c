/*
 * Restoring two NVM blocks: four bytes at 56EH to 0D718H (sum at 572H)
 * and two at 574H to 0D71CH (sum at 576H), zeroed when invalid. Replaces
 * diag_s56e.a66. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"
#include "asw/diag/diag.h"
#include "bits.h"

void Restore_Loop_s56e(void) __asm__("RESTORE_LOOP_S56E");
void Restore_Loop_s574(void) __asm__("RESTORE_LOOP_S574");

/* n bytes of the block at k to dst, when the block isn't to be reset and
   its sum (at k + n) is right */
static int restore(unsigned k, unsigned n, unsigned char *dst)
{
    unsigned i;

    if (FLAG(lv_vb_off_act) || TST(lv_ecu_stat, 2) || NVM_U16(k + n) != nvm_sum(k, n))
        return 0;
    for (i = 0; i < n; i++)
        dst[i] = NVM_U8(k + i);
    return 1;
}

void NVM_Restore_s56e(void)
{
    if (!restore(0x56E, 4, (unsigned char *)sum_obd_diag_ram_sum_cat_eff_1_diag__addr))
        Restore_Loop_s56e();
}

void NVM_Restore_s574(void)
{
    if (!restore(0x574, 2, (unsigned char *)ctr_mis_a__addr))
        Restore_Loop_s574();
}

void Restore_Loop_s56e(void)
{
    unsigned char *p = (unsigned char *)sum_obd_diag_ram_sum_cat_eff_1_diag__addr;
    unsigned i;

    for (i = 0; i < 4; i++)
        p[i] = 0;
}

void Restore_Loop_s574(void)
{
    unsigned char *p = (unsigned char *)ctr_mis_a__addr;
    unsigned i;

    for (i = 0; i < 2; i++)
        p[i] = 0;
}
