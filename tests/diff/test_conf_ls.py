"""asw/conf/conf_ls.c against the assembly it replaced (conf_ls.a66).

conf_lam and conf_cat_eff are 0, 1 or random; the callees run as they
are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677d150"     # last commit with the assembly version


def inputs(rng):
    return {ram("conf_lam"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
            ram("conf_cat_eff"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))])}


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Reset_LS_State_Group_1", 1000), ("Reset_LS_State_Group_2", 1000),
          ("Reset_LS_State_Group_3", 1000), ("Reset_LS_State_Group_4", 500),
          ("Reset_LS_Down_Carrier", 100))]
