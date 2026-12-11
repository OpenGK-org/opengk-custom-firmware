"""asw/crank.c against the assembly it replaced (crank.a66).

The segment number (seg_nr_isr) is 0-3 (the table at 65EFH, page 28H, has
a row per segment); the 32-bit capture is small, around C000h, or with a
high word (each bit length); the segment times random with zeros and
FFFFh.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ec55ddd"     # last commit with the assembly version


def inputs(rng):
    k = rng.random()
    if k < 0.3:
        tim = rng.randrange(1, 0x10000)
    elif k < 0.45:
        tim = rng.choice((0xBFFF, 0xC000, 0, 1, 0xFFFF))
    else:
        tim = rng.randrange(0x10000, 1 << rng.randrange(17, 33))
    v = {ram("seg_nr_isr"): bytes([rng.randrange(4)]),
         ram("seg_period_lo"): (tim & 0xFFFF).to_bytes(2, "little"),
         ram("seg_period_hi"): (tim >> 16).to_bytes(2, "little"),
         0xC940: b"".join(rng.choice((0, 0xFFFF, rng.randrange(1, 0x2000),
                                      rng.getrandbits(16))).to_bytes(2, "little") for _ in range(4))}
    return v


TESTS = [Case("Calc_N_Grd", inputs, returns=(), runs=100),
         Case("Tail_f0b7bc8_bf8", inputs, returns=(), runs=50),
         Case("Calc_Seg_Timing", inputs, returns=(), runs=8000)]
