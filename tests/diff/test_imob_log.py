"""asw/imob/imob_log.c against the assembly it was split from (imob_smartra_3.a66).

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


TESTS = [Case("Log_Event_f93c_Imob", inputs, returns=(), runs=500)]
