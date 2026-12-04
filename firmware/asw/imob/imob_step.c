/*
 * Immobilizer (SMARTRA): one cipher byte step, eight clock bits; during
 * send requests 4-7 and 8-11 the bit (imob_c2a6, inverted in the first
 * range) is shifted into the frame byte at 0C298H + the request, which
 * then counts on.
 *
 * Split from imob_smartra_3.a66 (the protocol arms ending in imob_smartra's
 * tail L_BD656 stay). The cipher clock (imob_cipher.c) reads no registers
 * on entry: callers.py's RH2/RH3/RH6 there are byte values combined with
 * word XOR/AND and only their low byte used. Callers read nothing
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"

void SMARTRA_Cipher_Step(void) __asm__("SMARTRA_CIPHER_STEP");
void SMARTRA_cipher_clock_bit(void) __asm__("SMARTRA_CIPHER_CLOCK_BIT");

#define REQ ZS_U8(smartra_send_req)
#define BYTE (*(unsigned char *)(0xC298U + REQ))

void SMARTRA_Cipher_Step(void)
{
    unsigned char i;

    for (i = 0; i < 8; i++) {
        SMARTRA_cipher_clock_bit();
        if (REQ > 3 && REQ < 8) {
            BYTE <<= 1;
            if (ZS_U8(imob_c2a6) != 1)
                BYTE |= 1;
        }
        if (REQ > 7 && REQ < 12) {
            BYTE <<= 1;
            if (ZS_U8(imob_c2a6) == 1)
                BYTE |= 1;
        }
    }
    REQ++;
}
