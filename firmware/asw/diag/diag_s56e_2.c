/*
 * Two NVM saves: four bytes at 0D718H (block offset 56EH) and two at
 * 0D71CH (574H), each followed by its xor_routine sum (tmp32_lo, 0F6F2H)
 * at the next word. Replaces diag_s56e_2.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void NVM_Save_s56e(void) __asm__("NVM_SAVE_S56E");
void NVM_Save_s574(void) __asm__("NVM_SAVE_S574");
unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");
void Elevated_Write_Routine_prg_zone_wrapper(unsigned lo, unsigned hi, unsigned src, unsigned n)
    __asm__("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER");

/* src is RAM in page 3; the block's word k as a linear address */
static void save(unsigned k, unsigned src, unsigned n)
{
    unsigned pag = ZS_U16(diag_f892);

    Elevated_Write_Routine_prg_zone_wrapper((ZS_U16(diag_f890) + k) | pag << 14, pag >> 2, src, n);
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
