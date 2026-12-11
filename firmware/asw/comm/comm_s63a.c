/*
 * The NVM block's bytes at 63AH/63BH (ccp_resume, ccp_resume_tries: the
 * CCP's RESUME request, SET_S_STATUS bit 2, and its retry count) with their xor_routine sum at 63CH: the
 * restore (cleared when lv_ecu_stat bit 2 is set or the sum is wrong; a
 * pending request sets ccp_engine_flags bit 9 and counts its retries, the
 * third clears it) and the save; and the constant 90000H (R4:R5).
 *
 * All far. Callers read nothing else afterwards (tools/callers.py).
 * Replaces comm_s63a.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "nvm.h"
#include "asw/comm/comm.h"
#include "bits.h"

#define req ZS_U8(ccp_resume)
#define tries ZS_U8(ccp_resume_tries)

unsigned long RetC_90000_160(void)
{
    return 0x90000UL;
}

void NVM_Restore_s63a(void)
{
    _putbit(0, ccp_engine_flags, 9);
    if (TST(lv_ecu_stat, 2) || NVM_U16(0x63C) != nvm_sum(0x63A, 2)) {
        req = 0;
        tries = 0;
        return;
    }
    req = NVM_U8(0x63A);
    tries = NVM_U8(0x63B);
    if (req == 0)
        return;
    _putbit(1, ccp_engine_flags, 9);
    if (tries == 3) {
        req = 0;
        tries = 0;
    } else {
        tries++;
    }
}

void NVM_Save_s63a(void)
{
    volatile unsigned sum;

    nvm_write(0x63A, ccp_resume__addr, 1);
    nvm_write(0x63B, ccp_resume_tries__addr, 1);
    sum = nvm_sum(0x63A, 2);
    nvm_write(0x63C, (unsigned)&sum, 2);
}
