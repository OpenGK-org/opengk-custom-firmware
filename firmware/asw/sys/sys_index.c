/*
 * Helpers of the CCP (comm_cmd01.c): a DAQ list's index in the six-entry
 * table at 4FA2H (6 when absent), a far address (segment
 * offset R12, segment R13, the caller's stacked words) as the near address
 * through whichever DPP holds its page (DPP0 first; 0 when none does),
 * and a word pair stored at a segment and offset (the second word at
 * offset + 2 in the same segment, no carry).
 *
 * All far. Callers read RL4/R4 (the results) and R9, which is saved
 * (tools/callers.py). Replaces sys_index.a66.
 */
#include "tables.h"
#include <c166.h>
#include "asw/sys/sys.h"

#define CMDS ((const unsigned char *)ccp_daq_list_ids__near)          /* page 28H, DPP1 */
#define DPP ((volatile unsigned *)0xFE00U)             /* DPP0-DPP3 */

unsigned CCP_Find_DAQ_List(unsigned id)
{
    unsigned i;

    for (i = 0; i < 6; i++)
        if (CMDS[i] == (unsigned char)id)
            break;
    return i;
}

unsigned Resolve_Paged_Addr(unsigned sof, unsigned seg)
{
    unsigned pag = seg << 2 | sof >> 14, pof = sof & 0x3FFF;

    if (pag == DPP[0])
        return pof;
    if (pag == DPP[1])
        return pof | 0x4000;
    if (pag == DPP[2])
        return pof | 0x8000;
    if (pag == DPP[3])
        return pof | 0xC000;
    return 0;
}

void Write_Far_U32(unsigned sof, unsigned seg, unsigned lo, unsigned hi)
{
    *(unsigned _huge *)_mkhp(sof, seg) = lo;
    *(unsigned _huge *)_mkhp((unsigned)(sof + 2), seg) = hi;
}
