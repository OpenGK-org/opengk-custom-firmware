"""asw/cp/cp_entry.c against the assembly it was split from (cp_deac.a66).

The purge configured or not, lv_cp_act bit 5 either way, the states and
flows random; the task entry runs the state lookup and either the
interruption machine and relative flow or the reset.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with these in cp_deac.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {ram("conf_cp"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
         ram("cp_state"): w(rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(16)))),
         ram("cp_norm_deac_state"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         ram("state_cp_ctl"): w(rng.choice((0, 1, 2, rng.getrandbits(16))))}
    for k in ("lv_cp_act", "lv_fcut_fast", "lv_act_diagcps", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(k)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("CanPurge_Deac_State", inputs, returns=(), runs=300),
         Case("CanPurge_Reset_Gated", inputs, returns=(), runs=300),
         Case("CanPurge_Ctl_Entry", inputs, returns=(), runs=4000),
         Case("Reset_cp_norm_deac_state_d74", inputs, returns=(), near=True, runs=100)]
