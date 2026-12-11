"""asw/accin/accin_ac.c against the assembly it replaced (accin_ac.a66).

The delay is a random word with small values; the flags are random, the
calibrated delay near it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version


def inputs(rng):
    t = rng.choice((0, 1, 2, 5, 0xFFFF, rng.randrange(0, 50), rng.getrandbits(16)))
    v = {ram("t_accin_dly"): t.to_bytes(2, "little")}
    for n in ("lv_act_aj", "state_out_req", "lv_im_p8_p7", "lv_im_acin", "lv_crk_tooth_err"):
        x = rng.getrandbits(16)
        if n in ("lv_im_acin", "lv_im_p8_p7"):
            x |= rng.getrandbits(16)
        else:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    if rng.random() < 0.5:
        v["cal"] = {cal("c_accin_dly_5"): bytes([rng.choice((0, t & 0xFF, (t + 1) & 0xFF, rng.getrandbits(8)))])}
    return v


TESTS = [Case("AcComp_AccIn_Dly5", inputs, returns=(), runs=2000),
         Case("AcComp_AccIn_Tick", inputs, returns=(), runs=2000)]
