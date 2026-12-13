"""asw/cp/cp_purge.c against the assembly it replaced (cp_purge.a66).

All are near (cp_deac.a66's jump table reaches them with JMPI); the
harness calls them near. lv_cp_act and lv_fcut_fast random, so every
arm runs; cp_t_state 3 or not; the flow around its limit. Also
cp_deac.a66's dispatcher CanPurge_Lookup_State, through its table at
0A06A6H (cp_state 0-6 and above), which reaches them with JMPI.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b6d2846"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    lim = rng.getrandbits(16)
    return {ram("lv_cp_act"): w(rng.getrandbits(16)), ram("lv_fcut_fast"): w(rng.getrandbits(16)),
            ram("cp_t_state"): w(rng.choice((3, 3, 0, 1, rng.getrandbits(16)))),
            ram("cp_flow_lim"): w(lim),
            ram("cp_state"): w(rng.choice((0, 1, 2, 3, 4, 5, 6, 7, rng.getrandbits(16)))),
            ram("rel_flow_cps"): w(rng.choice((lim, lim + 1, lim - 1, rng.getrandbits(16))))}


TESTS = [Case(f, inputs, returns=(), runs=r, near=True) for f, r in
         (("CanPurge_Calc_LamSum", 3000), ("CanPurge_Calc_Flow_2", 3000), ("CanPurge_State_Upd", 1000),
          ("CanPurge_State_Upd_2", 1000), ("Set_cp_state_fe8", 50), ("Nop_CP_Purge", 20),
          ("CanPurge_Lookup_State", 3000))]
