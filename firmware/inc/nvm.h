/*
 * The NVM adaptation block, for C callers: its page offset and page are in
 * nvm_blk_off/nvm_blk_pag. A read is EXTP with the offset as it is (_mkfp); a
 * write goes through the bootloader's elevated write, by linear address,
 * which the assembly built as (offset + k) | page << 14 (low word, an OR,
 * not an add) and page >> 2 (high word). xor_routine (comm_scan.a66) is a
 * reflected CRC-16 from 0FH over n bytes at page offset and page.
 */
#ifndef NVM_H
#define NVM_H

#include <c166.h>
#include "zone_syms.h"

void Elevated_Write_Routine_prg_zone_wrapper(unsigned lo, unsigned hi, unsigned src, unsigned n)
    __asm__("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER");
unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");

#define NVM_OFF ZS_U16(nvm_blk_off)
#define NVM_PAG ZS_U16(nvm_blk_pag)
#define NVM_U16(k) (*(const unsigned _far *)_mkfp(NVM_OFF + (k), NVM_PAG))
#define NVM_U8(k)  (*(const unsigned char _far *)_mkfp(NVM_OFF + (k), NVM_PAG))

/* n bytes of RAM at src to the block at k */
static inline void nvm_write(unsigned k, unsigned src, unsigned n)
{
    unsigned pag = NVM_PAG;

    Elevated_Write_Routine_prg_zone_wrapper((NVM_OFF + k) | pag << 14, pag >> 2, src, n);
}

/* the sum of n bytes of the block at k, through the linear address and
   back, as the assembly does */
static inline unsigned nvm_sum(unsigned k, unsigned n)
{
    unsigned lo = (NVM_OFF + k) | NVM_PAG << 14, hi = NVM_PAG >> 2;

    return xor_routine(lo & 0x3FFF, hi << 2 | lo >> 14, n);
}

#endif
