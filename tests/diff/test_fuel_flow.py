"""asw/fuel/fuel_flow.c against the assembly it replaced (tq_fcut.a66 and fuel_flow.a66).

The purge on or off (lv_cp_act bit 5), cp_state 0-7 or random (the
switch's range and both sides of it), cp_tra_state 2-9 or random, the
fast fuel cut bit (lv_fcut_fast bit 6) either way; the flows, air masses
and their factors small, large or random (the products saturating or
not), the step curves of the rate limit constant in some runs, the
injection factor c_iv_cp and the speed random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "54a0fdb"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def val(rng):
    return rng.getrandbits(rng.choice((4, 8, 12, 16, 16)))


def inputs(rng):
    v = {ram("lv_cp_act"): w(rng.getrandbits(16) | (0x20 if rng.random() < 0.85 else 0)),
         ram("lv_fcut_fast"): w(rng.getrandbits(16)),
         ram("cp_state"): w(rng.choice((0, 1, 2, 3, 3, 4, 5, 6, 7, rng.getrandbits(16)))),
         ram("cp_tra_state"): w(rng.choice((2, 3, 4, 5, 6, 7, 8, 9, rng.getrandbits(16))))}
    for n in ("cl_mmv_old", "rel_flow_cps_old_min", "maf_cyl", "maf_dly_mmv", "maf_cps_dly", "cl_mmv_di",
              "cl_mmv", "maf_cps_dly_2_mmv", "fuel_flow_add_ad_cp", "fuel_flow_add_ad_dly", "ti_add_ad_cp_1",
              "n_C93C"):
        v[ram(n)] = w(val(rng))
    c = {cal("c_iv_cp"): w(val(rng))}
    if rng.random() < 0.6:
        c[cal("ip_fuel_flow_lgrd_pos_cp__maf_cyl")] = w(val(rng)) * 6
        c[cal("ip_fuel_flow_lgrd_neg_cp__maf_cyl")] = w(val(rng)) * 6
    v["cal"] = c
    return v


TESTS = [Case("Calc_FuelFlow_Add_CP", inputs, returns=(), runs=5000)]
