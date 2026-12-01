"""asw/tq/tq_dif.c against the assembly it replaced (tq_dif.a66).

The integrators (32 bits each) and the difference are random with values
near 0 and the limits; the factors and limits are random calibration at
times. The flag bits choose the branch.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4e98b67"     # last commit with the assembly version

ACC = ("tq_dif_is_ad_acc_conv_inter", "tq_dif_is_ad_acc_1_inter", "tq_dif_is_ad_conv_inter",
       "tq_dif_is_ad_inter")
CAL = ("c_fac_tq_dif_is_ad", "c_fac_tq_dif_is_ad_acc", "c_fac_tq_dif_is_ad_acc_conv",
       "c_fac_tq_dif_is_ad_conv", "c_tq_dif_is_ad_acc_conv_max", "c_tq_dif_is_ad_acc_conv_min",
       "c_tq_dif_is_ad_acc_max", "c_tq_dif_is_ad_acc_min", "c_tq_dif_is_ad_conv_max",
       "c_tq_dif_is_ad_conv_min", "c_tq_dif_is_ad_max", "c_tq_dif_is_ad_min")


def w(rng):
    return rng.choice((0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.randrange(0, 0x200),
                       -rng.randrange(0, 0x200) & 0xFFFF, rng.getrandbits(16)))


def inputs(rng):
    v = {ram(n): w(rng).to_bytes(2, "little") + w(rng).to_bytes(2, "little") for n in ACC}
    v[ram("tq_dif_i_is")] = w(rng).to_bytes(2, "little")
    v[ram("tq_dif_is_ad_acc")] = w(rng).to_bytes(2, "little")
    for n in ("lv_ct", "state_out_fault", "abs_def"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in CAL:
        if rng.random() < 0.3:
            c[cal(n)] = w(rng).to_bytes(2, "little")
    if rng.random() < 0.3:
        c[cal("c_crlc_tq_dif_is_ad_acc")] = bytes([rng.getrandbits(8)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Reset_TQ_Dif_IS_Ad", inputs, returns=(), runs=50),
         Case("Calc_TQ_DIF_IS_AD", inputs, returns=(), runs=6000)]
