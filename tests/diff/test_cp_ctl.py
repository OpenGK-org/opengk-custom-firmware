"""asw/cp/cp_ctl.c against the assembly it was split from (di.a66).

cp_norm_deac_state 0, 1, 2 or random, state_cp_ctl 0, 1, 2 or random
(equal to it in some runs), the interruption timers on their limits,
c_t_wait_ramp_open 0 or not, cp_state 1 or not; the saved and live values
random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with this in di.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    st = rng.choice((0, 0, 1, 2, rng.getrandbits(16)))
    tm, tr = rng.getrandbits(16), rng.getrandbits(16)
    v = {ram("cp_norm_deac_state"): w(st),
         ram("state_cp_ctl"): w(rng.choice((0, 1, 2, st, rng.getrandbits(16)))),
         ram("t_di_max_cp"): w(tm), ram("t_di_ramp_open_cp"): w(tr),
         ram("cp_state"): w(rng.choice((1, 3, 4, rng.getrandbits(16)))),
         "cal": {cal("c_t_di_max_cp"): w(rng.choice((tm, tm + 1, rng.getrandbits(16)))),
                 cal("c_t_di_ramp_open_cp"): w(rng.choice((tr, tr + 1, rng.getrandbits(16)))),
                 cal("c_t_wait_ramp_open"): w(rng.choice((0, rng.getrandbits(16))))}}
    for n in ("lv_fcut_fast", "lv_cp_act"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("CanPurge_Control_SM", inputs, returns=(), near=True, runs=4000)]
