/*
 * The CCP slave's memory regions and checksum (comm_cmd01.c): the region
 * an access falls in (CCP_Find_Region: the download's four regions or the
 * upload's and checksum's six, flags_fd3a bit 2 the region's flag) and the
 * CRC-16 of BUILD_CHKSUM. Replaces cp_crc16.a66 (then misfiled with the
 * canister purge). Callers read R4 (RL4 from the lookup) and nothing else
 * (tools/callers.py).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "bits.h"
#include "asw/comm/comm.h"

/* the region tables in page 28H (through DPP1) */
struct region {
    unsigned long start, end;
    unsigned char id, flag;
};
_Static_assert(sizeof(struct region) == 10, "the OEM table layout");
#define REGIONS_0 ((const struct region *)ccp_regions_0__near)   /* sel 0: 6 regions */
#define REGIONS_1 ((const struct region *)ccp_regions_1__near)   /* else: 4 regions */
#define CRC_TABLE ((const unsigned *)ccp_crc16_tab__near)        /* 256 words */

/* RL4: the id of the first region that holds addr .. addr + len - 1 (32-bit
   arithmetic), 0 when none does; flags_fd3a bit 2 from that region's flag.
   (The assembly passed the flag through PSW.USR0, which no caller reads.) */
unsigned CCP_Find_Region(unsigned long addr, unsigned len, unsigned sel)
{
    const struct region *r = sel ? REGIONS_1 : REGIONS_0;
    unsigned n = sel ? 4 : 6;

    for (; n; n--, r++) {
        if (addr < r->start || addr > r->end || addr + len - 1 > r->end)
            continue;
        PUTFLAG(r->flag != 0, ccp_region_flag);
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
