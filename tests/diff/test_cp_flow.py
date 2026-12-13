"""Part of asw/cp/cp_flow.c (was asw/di.c) against cp_purge_2.a66, which it came from.

Calc_MAF_Cyl_Delay: the air mass, its delay states and filter random, the
time constant curve constant in some runs. CanPurge_Calc_FuelFlow: the
lambda deviation and filtered air mass random, the delay counter 0, 1 or
random, the fuel flow negative in some runs, the purge air mass 0 or not,
cl's limit on its value, the pressure and cp_fuel_lim on their limits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with these in cp_purge_2.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    prs = rng.randint(-0x4000, 0x4000)
    v = {ram("lam_sum_cp"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("maf_cps_dly_2_mmv"): w(rng.choice((0, rng.getrandbits(16), rng.getrandbits(8)))),
         ram("prs_cps"): w(prs), ram("cp_fuel_lim"): w(rng.choice((0, 1, 0xFFFF, rng.getrandbits(16)))),
         ram("cp_state"): w(rng.choice((3, 4, rng.getrandbits(16)))),
         ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)),
         "cal": {cal("c_prs_max_3_cps"): w(rng.choice((prs, prs - 1, rng.getrandbits(16)))),
                 cal("c_fuel_fac_cp"): w(rng.choice((0x100, rng.getrandbits(16)))),
                 cal("c_cl_max_cp"): w(rng.getrandbits(16))}}
    for k in ("maf_cyl", "maf_cyl_old", "maf_cyl_old2", "maf_cyl_dly", "maf_cyl_dly_old", "maf_dly_mmv",
              "lam_dif_cp", "fuel_flow_add_ad_dly", "cl", "cl_mmv"):
        v[ram(k)] = w(rng.choice((rng.getrandbits(16), rng.getrandbits(rng.choice((4, 8, 12))))))
    if rng.random() < 0.3:
        v["cal"][cal("ip_t_dly_cp__maf_cyl")] = w(rng.getrandbits(rng.choice((4, 8, 16)))) * 6
    return v


TESTS = [Case("Calc_MAF_Cyl_Delay", inputs, returns=(), near=True, runs=3000),
         Case("CanPurge_Calc_FuelFlow", inputs, returns=(), near=True, runs=5000)]
