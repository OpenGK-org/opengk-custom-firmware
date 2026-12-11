"""Part of asw/imob/imob_fmy.c against imob_smartra_3.a66, which it came from.

The send request around 0Bh, the event ring's indexes 0-31, equal or one
apart.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e2f041"     # last commit with this in imob_smartra_3.a66


def inputs(rng):
    wr = rng.getrandbits(5)
    return {ram("smartra_send_req"): bytes([rng.choice((0x0A, 0x0B, 0x0C, rng.getrandbits(8)))]),
            ram("tq_mid_wr"): bytes([wr]), ram("tq_mid_rd"): bytes([rng.choice(((wr + 1) & 31, wr, rng.getrandbits(5)))])}


TESTS = [Case("Queue_SMARTRA_Cipher_Step", inputs, returns=(), runs=500)]
