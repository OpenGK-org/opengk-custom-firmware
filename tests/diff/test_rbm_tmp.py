"""asw/rbm/rbm_tmp.c against the assembly it replaced (rbm_tmp.a66).

The members' counter pairs are in RAM at 0CF1AH, one every 6 bytes (the
image's table at 46C0H, page 28H). They are random with zeros, equal
ratios (a member's pair repeated or scaled) and small values; dst is a
RAM buffer away from them. R12 of Calc_RBM_Ratio_Tmp is a group 0-4 or
another byte.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

CTR = 0xCF1A
DST = 0xD600         # away from the counters and the RBM variables (0C702H-0C70EH)


def counters(rng):
    v = {}
    prev = (1, 1)
    for i in range(19):
        k = rng.random()
        if k < 0.15:
            comp, cdn = 0, 0
        elif k < 0.3:
            comp, cdn = prev
        elif k < 0.4:
            comp, cdn = prev[0] * 2 & 0xFFFF, prev[1] * 2 & 0xFFFF
        elif k < 0.7:
            comp, cdn = rng.randrange(0, 40), rng.randrange(0, 40)
        else:
            comp, cdn = rng.getrandbits(16), rng.getrandbits(16)
        prev = (comp, cdn)
        v[CTR + 6 * i] = comp.to_bytes(2, "little") + cdn.to_bytes(2, "little")
    for n in ("ctr_cdn_obd_rbm", "ctr_igk_cyc_rbm"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    v["R12"] = DST
    return v


def ratio(rng):
    v = counters(rng)
    v["R12"] = rng.choice((0, 1, 2, 3, 4, 0x105, rng.getrandbits(16)))
    v["R13"] = DST
    return v


TESTS = [
    Case("OBD_Mode09_Build_IUMPR", counters, returns=("RL4",), runs=2000),
    Case("Calc_RBM_Ratio_Tmp", ratio, returns=("RL4",), runs=2000),
    Case("Reset_RBM_Ctrs", counters, returns=("RL4",), runs=200),
]
