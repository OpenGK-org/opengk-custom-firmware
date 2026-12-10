"""asw/cp/cp_deac.c against the assembly it replaced (cp_deac.a66).

All near (the task entry calls the dispatcher with CALLA, its table reached
the transitions with JMPI). cp_state 0-7 or random (the switch's range
and above it), lv_cp_act with bits 7-12 each set in about half the runs,
cp_norm_deac_state 0, 1, 2 or random, c_t_wait_ramp_open 0, 1 or random; the
arms' other inputs (lv_fcut_fast, cp_t_state 3 or not, the flow around
its limit) as in test_cp_purge.py.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "54a0fdb"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    lim = rng.getrandbits(16)
    return {ram("lv_cp_act"): w(rng.getrandbits(16)), ram("lv_fcut_fast"): w(rng.getrandbits(16)),
            ram("cp_t_state"): w(rng.choice((3, 3, 0, 1, rng.getrandbits(16)))),
            ram("cp_flow_lim"): w(lim),
            ram("cp_state"): w(rng.choice((0, 1, 1, 2, 2, 3, 4, 5, 6, 7, rng.getrandbits(16)))),
            ram("cp_norm_deac_state"): w(rng.choice((0, 1, 1, 2, rng.getrandbits(16)))),
            ram("state_cp_ctl"): w(rng.getrandbits(16)), ram("cp_tra_state"): w(rng.getrandbits(16)),
            ram("rel_flow_cps"): w(rng.choice((lim, lim + 1, lim - 1, rng.getrandbits(16)))),
            "cal": {cal("c_t_wait_ramp_open"): w(rng.choice((0, 0, 1, rng.getrandbits(16))))}}


TESTS = [Case(f, inputs, returns=(), runs=r, near=True) for f, r in
         (("CanPurge_Lookup_State", 5000), ("CanPurge_Trans_Deac", 2000), ("CanPurge_Trans_Act", 2000))]
