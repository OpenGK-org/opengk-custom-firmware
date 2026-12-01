/*
 * The CO/idle injection-time adaptation ti_co_is, kept in the NVM block
 * (page offset diag_f890, page diag_f892) at 63EH. Replaces co.a66.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Calc_TI_CO_IS(void) __asm__("CALC_TI_CO_IS");
void NVM_Save_s63e(void) __asm__("NVM_SAVE_S63E");
void Reset_Dc97a_c38(void) __asm__("RESET_DC97A_C38");
void Elevated_Write_Routine_prg_zone_wrapper(unsigned lo, unsigned hi, unsigned src, unsigned n)
    __asm__("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define nvm_off ZS_U16(diag_f890)
#define nvm_pag ZS_U16(diag_f892)
#define ti_mem  ZS_U16(lv_ti_c97a)

void Calc_TI_CO_IS(void)
{
    unsigned v;

    if (TST(lv_conf_mis, 0) || TST(can_fd58, 2)) {
        Reset_Dc97a_c38();
        return;
    }
    v = *(const unsigned _far *)_mkfp(nvm_off + 0x63E, nvm_pag);
    ti_mem = v;
    ti_co_is = (int)v;
}

/* the RAM copy (0C97AH, one word) back to the NVM block, by linear address */
void NVM_Save_s63e(void)
{
    unsigned pag = nvm_pag;

    Elevated_Write_Routine_prg_zone_wrapper((nvm_off + 0x63E) | pag << 14, pag >> 2, 0xC97A, 2);
}

void Reset_Dc97a_c38(void)
{
    ti_mem = 0;
    ti_co_is = 0;
}
