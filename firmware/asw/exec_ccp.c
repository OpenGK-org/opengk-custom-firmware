/*
 * CCP_Validate_Program: the CCP RAM page's flash-back. The image saved at
 * 088000H (its length, the sum of the regions' lengths in the table at
 * 4F7AH in page 28H, then its xor_routine CRC, then the bytes from
 * 088004H) is checked, and when it is there (its first word not FFFFH)
 * and both match, copied back to the regions (the DAQ lists and their
 * ODTs at 0E1B6H-0E53BH).
 *
 * Far; CCP_Checksum_Gate (comm_ccp_5.a66) calls it and reads nothing
 * afterwards. Split from exec.a66, which keeps the bootloader exec magic
 * and parameters (Phase 4).
 */
#include <c166.h>

void CCP_Validate_Program(void) __asm__("CCP_VALIDATE_PROGRAM");
unsigned xor_routine(unsigned pof, unsigned pag, unsigned n) __asm__("XOR_ROUTINE");

#define REGIONS ((const unsigned *)0x4F7AU)                 /* 0A0F7AH (DPP1): dest, length */
#define IMAGE(k) (*(const unsigned _huge *)(0x88000UL + (k)))

void CCP_Validate_Program(void)
{
    const unsigned *r;
    unsigned sum = 0;

    if (IMAGE(0) != 0xFFFF) {
        for (r = REGIONS; r[0] != 0; r += 2)
            sum += r[1];
        if (sum != IMAGE(0) || xor_routine(4, 0x22, sum) != IMAGE(2))
            sum = 0;
    }
    if (sum == 0)
        return;
    {
        const unsigned char _huge *src = (const unsigned char _huge *)0x88004UL;

        for (r = REGIONS; r[0] != 0; r += 2) {
            unsigned char *d = (unsigned char *)r[0];
            unsigned n;

            for (n = r[1]; n != 0; n--)
                *d++ = *src++;
        }
    }
}
