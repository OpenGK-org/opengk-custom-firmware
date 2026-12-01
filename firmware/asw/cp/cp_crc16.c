/*
 * Flash region lookup and CRC-16 for the KWP download (comm_flash*.a66).
 * Replaces cp_crc16.a66. Callers read R4 (RL4 from the lookup) and nothing
 * else (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"

/* (the OEM name; it finds the flash region of a download) */
unsigned CanPurge_SetAct_2(unsigned long addr, unsigned len, unsigned sel)
    __asm__("CANPURGE_SETACT_2");
unsigned Calc_CRC16_Flash(unsigned long addr, unsigned len) __asm__("CALC_CRC16_FLASH");

#define BIT(n) (1U << (n))

/* the region tables in page 28H (through DPP1) */
struct region {
    unsigned long start, end;
    unsigned char id, flag;
};
_Static_assert(sizeof(struct region) == 10, "the OEM table layout");
#define REGIONS_0 ((const struct region *)0x4D1A)   /* sel 0: 6 regions */
#define REGIONS_1 ((const struct region *)0x4CF2)   /* else: 4 regions */
#define CRC_TABLE ((const unsigned *)0x4D56)        /* 256 words */

/* RL4: the id of the first region that holds addr .. addr + len - 1 (32-bit
   arithmetic), 0 when none does; lv_cp_act bit 2 from that region's flag.
   (The assembly passed the flag through PSW.USR0, which no caller reads.) */
unsigned CanPurge_SetAct_2(unsigned long addr, unsigned len, unsigned sel)
{
    const struct region *r = sel ? REGIONS_1 : REGIONS_0;
    unsigned n = sel ? 4 : 6;

    for (; n; n--, r++) {
        if (addr < r->start || addr > r->end || addr + len - 1 > r->end)
            continue;
        /* BSET/BCLR: written as an if/else of |= and &=, the bit becomes a
           read-modify-write of the word, not atomic (compiler issue 33) */
        _putbit(r->flag != 0, lv_cp_act, 2);
        return r->id;
    }
    return 0;
}

/* CRC-16 (initial value FFFFh, MSB first, table-driven) over len bytes at
   the linear address addr */
unsigned Calc_CRC16_Flash(unsigned long addr, unsigned len)
{
    unsigned crc = 0xFFFF;

    for (; len; len--, addr++)
        crc = crc << 8 ^ CRC_TABLE[(crc >> 8 ^ *(const unsigned char _huge *)addr) & 0xFF];
    return crc;
}
