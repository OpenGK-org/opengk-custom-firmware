/*
 * The NVM block's bytes at 63AH/63BH (kwp_c365, kwp_c366: a pending
 * request and its retry count) with their xor_routine sum at 63CH: the
 * restore (cleared when can_fd58 bit 2 is set or the sum is wrong; a
 * pending request sets ccp_engine_flags bit 9 and counts its retries, the
 * third clears it) and the save; and the constant 90000H (R4:R5).
 *
 * All far. Callers read nothing else afterwards (tools/callers.py).
 * Replaces comm_s63a.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "nvm.h"

unsigned long RetC_90000_160(void) __asm__("RETC_90000_160");
void NVM_Restore_s63a(void) __asm__("NVM_RESTORE_S63A");
void NVM_Save_s63a(void) __asm__("NVM_SAVE_S63A");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define req ZS_U8(kwp_c365)
#define tries ZS_U8(kwp_c366)

unsigned long RetC_90000_160(void)
{
    return 0x90000UL;
}

void NVM_Restore_s63a(void)
{
    _putbit(0, ccp_engine_flags, 9);
    if (TST(can_fd58, 2) || NVM_U16(0x63C) != nvm_sum(0x63A, 2)) {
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

    nvm_write(0x63A, kwp_c365__addr, 1);
    nvm_write(0x63B, kwp_c366__addr, 1);
    sum = nvm_sum(0x63A, 2);
    nvm_write(0x63C, (unsigned)&sum, 2);
}
