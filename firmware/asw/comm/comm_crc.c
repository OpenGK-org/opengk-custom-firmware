/*
 * xor_routine: the reflected CRC-16 (polynomial A001H, the table of 256
 * words at 0A25F6H in page 28H) over n bytes at a page offset and page,
 * from 0FH. The NVM blocks' checksums (nvm.h) and the bootloader's block
 * checks use it.
 *
 * Far; its callers read only R4 afterwards (tools/callers.py). Split from
 * comm_magic.a66.
 */
#include <c166.h>

unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");

#define TABLE ((const unsigned *)0x65F6U)                  /* 0A25F6H (DPP1) */

unsigned xor_routine(unsigned pof, unsigned pag, unsigned n)
{
    unsigned crc = 0x0F, end = pof + n;

    while (pof < end) {
        unsigned char b = *(const unsigned char _far *)_mkfp(pof, pag);

        pof++;
        crc = (crc >> 8) ^ TABLE[(unsigned char)(b ^ crc)];
    }
    return crc;
}
