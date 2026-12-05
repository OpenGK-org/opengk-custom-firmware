"""asw/sys/sys_conf.c against the assembly it was split from (sys_stack.a66).

Calc_Conf_Lam and Calc_Conf_CP: c_conf_lam and c_conf_cp 0-3 or random,
conf_lam 0-2 or random, lv_conf_mis random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "669344c"


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    return {ram("lv_conf_mis"): rng.getrandbits(16).to_bytes(2, "little"),
            ram("conf_lam"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))), ram("conf_cp"): b(rng.getrandbits(8)),
            "cal": {cal("c_conf_lam"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
                    cal("c_conf_cp"): b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8))))}}


TESTS = [Case("Calc_Conf_Lam", inputs, returns=(), runs=500),
         Case("Calc_Conf_CP", inputs, returns=(), runs=1000)]
