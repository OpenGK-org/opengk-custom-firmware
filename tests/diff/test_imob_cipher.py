"""asw/imob/imob_cipher.c against the assembly it replaced (imob_cipher.a66).

The shift register random; the key and challenge pointers (p_cipher_key,
p_cipher_chal) at random bytes in RAM (0CE00H, 0CE40H), the byte index 0-3
(sometimes past), the bit mask a single bit (sometimes 0 or random), the
loaded flag (lv_er_carb_b4 bit 2) random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "aea1f1e"     # last commit with the assembly version

KEY, CHAL, ID = 0xCE00, 0xCE40, 0xCE80


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def clock(rng):
    return {ram("smartra_sr_hi"): rnd(rng, 6), ram("p_cipher_key"): w(KEY), ram("p_cipher_chal"): w(CHAL),
            KEY: rnd(rng, 8), CHAL: rnd(rng, 8),
            ram("smartra_key_bit"): b(rng.choice((0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1, 1, 0, rng.getrandbits(8)))),
            ram("smartra_key_byte"): b(rng.choice((0, 1, 2, 3, 3, rng.randint(4, 7)))),
            ram("smartra_out"): b(rng.getrandbits(8)), ram("lv_er_carb_b4"): w(rng.getrandbits(16))}


def load(rng):
    v = clock(rng)
    v.update({ID: rnd(rng, 4), "R12": KEY, "R13": ID, "R14": CHAL})
    return v


TESTS = [Case("SMARTRA_cipher_clock_bit", clock, returns=(), runs=6000),
         Case("SMARTRA_cipher_output_sbox", clock, returns=("RL4",), runs=4000),
         Case("SMARTRA_load_response_compare", load, returns=(), runs=1000)]
