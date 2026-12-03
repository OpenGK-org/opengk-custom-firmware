/*
 * The SMARTRA cipher: a 48-bit shift register (imob_ca5e, ca60, ca62,
 * high to low), its output bit the S-box at 48C8H (page 28H) indexed by
 * five 4-bit taps, each tap a bit of 9E34H or 8E66H. While loading
 * (lv_er_carb_b4 bit 2 clear) each clock feeds the next bit of the
 * challenge xor the key (bytes at the pointers ca66 and ca64, bit c2a4 of
 * byte c2a5) xor the output into bit 0; after the 32 bits, the feedback is
 * the parity (table at 48E8H, by nibble) of the register's taps.
 * Replaces imob_cipher.a66. Callers read no registers afterwards beyond
 * R6-R9 and the result (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void SMARTRA_load_response_compare(const unsigned char *key, const unsigned char *id,
                                   const unsigned char *chal) __asm__("SMARTRA_LOAD_RESPONSE_COMPARE");
void SMARTRA_cipher_clock_bit(void) __asm__("SMARTRA_CIPHER_CLOCK_BIT");
unsigned char SMARTRA_cipher_output_sbox(void) __asm__("SMARTRA_CIPHER_OUTPUT_SBOX");

#define B(a) (*(const unsigned char *)(a))
#define SR0 ZS_U16(imob_ca5e)            /* the register's high word */
#define SR1 ZS_U16(imob_ca60)
#define SR2 ZS_U16(imob_ca62)
#define BIT_MASK ZS_U8(imob_c2a4)
#define BYTE_IDX ZS_U8(imob_c2a5)
#define OUT ZS_U8(imob_c2a6)
#define LOADED TST(lv_er_carb_b4, 2)
#define TST(w, n) (((w) & (1U << (n))) != 0)
#define BT(w, n) (((w) >> (n)) & 1U)
#define NIB(w0, a, w1, b, w2, c, w3, d) \
    (BT(w0, a) << 3 | BT(w1, b) << 2 | BT(w2, c) << 1 | BT(w3, d))
#define TAP(n, mask) (((0x8000U >> (n)) & (mask)) != 0)

void SMARTRA_load_response_compare(const unsigned char *key, const unsigned char *id,
                                   const unsigned char *chal)
{
    ZS_U16(imob_ca66) = (unsigned)chal;
    ZS_U16(imob_ca64) = (unsigned)key;
    ZS_U8(imob_ca5f) = id[0];
    ZS_U8(imob_ca5e) = id[1];
    ZS_U8(imob_ca61) = id[2];
    ZS_U8(imob_ca60) = id[3];
    ZS_U8(imob_ca63) = key[4];
    ZS_U8(imob_ca62) = key[5];
    BIT_MASK = 0x80;
    BYTE_IDX = 0;
    _putbit(0, lv_er_carb_b4, 2);
    OUT = 0;
}

unsigned char SMARTRA_cipher_output_sbox(void)
{
    unsigned r0 = SR0, r1 = SR1, r2 = SR2;
    unsigned i;

    i = TAP(NIB(r2, 1, r2, 3, r2, 4, r2, 13), 0x9E34U);
    i = i << 1 | TAP(NIB(r2, 14, r1, 0, r1, 2, r1, 3), 0x8E66U);
    i = i << 1 | TAP(NIB(r1, 5, r1, 8, r1, 10, r1, 14), 0x8E66U);
    i = i << 1 | TAP(NIB(r0, 0, r0, 1, r0, 3, r0, 7), 0x8E66U);
    i = i << 1 | TAP(NIB(r0, 9, r0, 10, r0, 12, r0, 13), 0x9E34U);
    return B(0x48C8U + i);
}

void SMARTRA_cipher_clock_bit(void)
{
    unsigned fb = 0;

    OUT = SMARTRA_cipher_output_sbox();
    if (LOADED) {
        unsigned t = (SR0 & 0xB380U) ^ (SR1 & 0x8322U) ^ (SR2 & 0x0073U);

        fb = (t & 0xFF) ^ (t >> 8);
    }
    SR0 = SR0 << 1 | SR1 >> 15;
    SR1 = SR1 << 1 | SR2 >> 15;
    SR2 <<= 1;
    if (!LOADED) {
        unsigned m = BIT_MASK;
        unsigned x = (B(ZS_U16(imob_ca66) + BYTE_IDX) & m) ^ (B(ZS_U16(imob_ca64) + BYTE_IDX) & m);

        if ((x != 0) != OUT)
            SR2 |= 1;
        BIT_MASK = m >> 1;
        if (BIT_MASK == 0) {
            BYTE_IDX++;
            if (BYTE_IDX < 4)
                BIT_MASK = 0x80;
            else
                _putbit(1, lv_er_carb_b4, 2);
        }
    } else if (B(0x48E8U + (fb & 15)) != B(0x48E8U + (fb >> 4))) {
        SR2 |= 1;
    }
}
