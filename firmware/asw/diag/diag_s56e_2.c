/*
 * Two NVM saves: four bytes at 0D718H (block offset 56EH) and two at
 * 0D71CH (574H), each followed by its xor_routine sum (tmp32_lo, 0F6F2H)
 * at the next word. Replaces diag_s56e_2.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "asw/diag/diag.h"
#include "nvm.h"

/* src is RAM in page 3; the block's word k as a linear address */
static void save(unsigned k, unsigned src, unsigned n)
{
    unsigned pag = ZS_U16(nvm_blk_pag);

    Elevated_Write_Routine_prg_zone_wrapper((ZS_U16(nvm_blk_off) + k) | pag << 14, pag >> 2, src, n);
}

void NVM_Save_s56e(void)
{
    ZS_U16(tmp32_lo) = xor_routine(0xD718 & 0x3FFF, 0xD718 >> 14, 4);
    save(0x56E, 0xD718, 4);
    save(0x572, 0xF6F2, 2);
}

void NVM_Save_s574(void)
{
    ZS_U16(tmp32_lo) = xor_routine(0xD71C & 0x3FFF, 0xD71C >> 14, 2);
    save(0x574, 0xD71C, 2);
    save(0x576, 0xF6F2, 2);
}
