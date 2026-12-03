"""asw/session_math.c against the assembly it was split from (session.a66).

Abs_S16_Simple: R12 0, 1, -1, 7FFFh, -8000h or random. Read_DPP_Reg: R4
random (each DPP); R4 and R5 compared. mul32: R4:R5 and R10:R11 random,
with one or both high words 0 in some runs (the assembly skips those
products); R4 and R5 compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "0e636ac"     # last commit with these in session.a66


def r12(rng):
    return {"R12": rng.choice((0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16)))}


def r4(rng):
    return {"R4": rng.getrandbits(16)}


def mul(rng):
    def hi():
        return rng.choice((0, 0, rng.getrandbits(16), 1))
    return {"R4": rng.getrandbits(16), "R5": hi(), "R10": rng.getrandbits(16), "R11": hi()}


TESTS = [Case("Abs_S16_Simple", r12, returns=("R4",), runs=500),
         Case("Read_DPP_Reg", r4, returns=("R4", "R5"), runs=500),
         Case("mul32", mul, returns=("R4", "R5"), runs=2000)]
