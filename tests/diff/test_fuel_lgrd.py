"""asw/fuel/fuel_lgrd.c against the assembly it was split from (fuel_flow.a66).

The target (R12) and current value (R13) apart by about the rising or
falling step, the step curves constant in some runs, the air mass random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with this in fuel_flow.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    cur = rng.getrandbits(16)
    c = {}
    up, dn = rng.getrandbits(rng.choice((4, 8, 12))), rng.getrandbits(rng.choice((4, 8, 12)))
    if rng.random() < 0.6:
        c[cal("ip_fuel_flow_lgrd_pos_cp__maf_cyl")] = w(up) * 6
        c[cal("ip_fuel_flow_lgrd_neg_cp__maf_cyl")] = w(dn) * 6
    d = rng.choice((up, up + 1, -dn, -dn - 1, 0, rng.randint(-0x8000, 0x7FFF)))
    return {"R12": (cur + d) & 0xFFFF, "R13": cur, ram("maf_cyl"): w(rng.getrandbits(16)), "cal": c}


TESTS = [Case("Calc_FuelFlow_Lgrd", inputs, returns=("R4",), near=True, runs=4000)]
