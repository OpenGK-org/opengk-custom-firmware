"""asw/comm/comm_crc.c against the assembly it was split from (comm_magic.a66).

xor_routine: n (0-64, or large enough that the end wraps) bytes at a page
offset and page: page 3 (RAM at 0E300H, the offset's top bits random)
with random data, or page 24H (the calibration) anywhere; R4 compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "7d937e2"


def inputs(rng):
    if rng.random() < 0.6:
        off, pag = 0x2300 | rng.choice((0, 0x4000, 0x8000, 0xC000)), 3
    else:
        off, pag = rng.randrange(0, 0x3F00), 0x24
    n = rng.choice((0, 1, 2, rng.randint(0, 64), rng.randint(0, 64), (0x10000 - off) + rng.randint(0, 8)))
    return {"R12": off, "R13": pag, "R14": n & 0xFFFF, 0xE300: bytes(rng.getrandbits(8) for _ in range(0x48))}


TESTS = [Case("xor_routine", inputs, returns=("R4",), runs=3000)]
