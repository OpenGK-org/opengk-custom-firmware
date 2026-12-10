"""Part of asw/imob/imob_smartra_5.c against imob_smartra_5.a66, which it came from.

The seed, the watchdog counter and the coolant temperature random (the
seed's low word near FFFFh in some runs, so the add carries); R4/R5
compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with this in imob_smartra_5.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    return {ram("smartra_lcg_seed"): w(rng.choice((0xFFFF, 0xFFF0, rng.getrandbits(16)))),
            ram("smartra_lcg_const"): w(rng.getrandbits(16)),
            ram("ctr_wdt_service"): w(rng.getrandbits(16)),
            ram("tco"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}


TESTS = [Case("SMARTRA_gen_challenge_lcg", inputs, returns=("R4", "R5"), runs=2000)]
