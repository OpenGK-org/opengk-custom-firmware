"""asw/aj/aj_cyl.c against the assembly it replaced (aj_cyl.a66).

The coolant temperature and the calibration near each other; the groups'
callees run as they are, on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version


def inputs(rng):
    v = {ram("tco"): bytes([rng.choice((0, 0x50, 0x60, 0x70, 0xFF, rng.getrandbits(8)))])}
    c = {}
    for n in ("c_tco_5_cfa", "c_accout_tco_hys"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 5, 0x50, 0x60, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("CylCalc_Group_1", 1000), ("Set_lv_act_aj", 2000), ("CylCalc_Group_2", 1000),
          ("CylCalc_Group_3", 1000))]
