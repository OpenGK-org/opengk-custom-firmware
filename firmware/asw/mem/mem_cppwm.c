/*
 * The purge flow adaptation memory (cppwm_ad_mem, flow_cor_cps_old) from
 * the NVM block (page offset diag_f890, page diag_f892) at 1FAH, checked
 * against the xor_routine sum at 1FEH. Replaces mem_cppwm.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void CanPurge_Adapt_Flow(void) __asm__("CANPURGE_ADAPT_FLOW");
void Reset_cppwm_ad_mem_ee0(void) __asm__("RESET_CPPWM_AD_MEM_EE0");
unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define nvm_off ZS_U16(diag_f890)
#define nvm_pag ZS_U16(diag_f892)
#define NVM(k)  (*(const unsigned _far *)_mkfp(nvm_off + (k), nvm_pag))

void CanPurge_Adapt_Flow(void)
{
    unsigned lo, hi, sum;

    if (conf_cp == 0 || (TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2)) {
        Reset_cppwm_ad_mem_ee0();
        return;
    }
    /* the linear address, then back to page offset and page, as the assembly does */
    lo = (nvm_off + 0x1FA) | nvm_pag << 14;
    hi = nvm_pag >> 2;
    sum = xor_routine(lo & 0x3FFF, hi << 2 | lo >> 14, 4);
    if (NVM(0x1FE) != sum) {
        Reset_cppwm_ad_mem_ee0();
        return;
    }
    cppwm_ad_mem = NVM(0x1FA);
    flow_cor_cps_old = NVM(0x1FC);
}

void Reset_cppwm_ad_mem_ee0(void)
{
    cppwm_ad_mem = 0;
    flow_cor_cps_old = 0;
}
