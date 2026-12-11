"""asw/lamb/lamb_er.c against the assembly it replaced (lamb_er.a66): the
enable and state flags each set or clear; the delay counter 0, 1 or
random; the adaptation value and step around the calibrated limits
(written into both images), both signs; the roughness, MAF, speed and
temperature random (the firmware's own maps)."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "1e521a8"     # last commit with the assembly version


def flags(rng, bits, p=0.4):
    w = rng.getrandbits(16)
    for x in bits:
        w &= ~(1 << x)
        if rng.random() < p:
            w |= 1 << x
    return w


def word(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF)) if rng.random() < 0.2 else rng.getrandbits(16)


def inputs(rng):
    bol = rng.randint(-0x800, 0) & 0xFFFF
    tol = rng.randint(0, 0x800)
    return {
        ram("lv_carb_err"): flags(rng, (14,), 0.85), ram("lv_ct"): flags(rng, (1, 4, 7, 8, 9), 0.3),
        ram("lv_err_tps_det"): flags(rng, (2,), 0.1), ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (13, 14), 0.3),
        ram("lamb_er_ad_mem"): word(rng), ram("lamb_er_ad_clc"): word(rng),
        ram("lamb_er_ad_cor_dly_ctr"): rng.choice((0, 0, 1, rng.getrandbits(16))),
        ram("er_std_av_sword_1_"): word(rng), ram("lamb_er_ad_cor"): word(rng),
        ram("lamb_er_ad_fac"): word(rng), ram("maf_word"): word(rng), ram("n_32"): bytes([rng.getrandbits(8)]),
        ram("tco"): bytes([rng.getrandbits(8)]),
        "cal": {cal("c_lamb_er_ad_bol"): bol.to_bytes(2, "little"), cal("c_lamb_er_ad_tol"): tol.to_bytes(2, "little"),
                cal("c_lamb_er_ad_cor_dly"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_lamb_er_ad_cor_dec"): bytes([rng.getrandbits(8)])},
    }


TESTS = [
    Case("Calc_Lamb_ER_Adapt", inputs, returns=(), runs=3000),
    Case("Lookup_Lamb_ER_Ad_Fac", inputs, returns=(), runs=500),
    Case("Reset_ti_er_ad_f4a", inputs, returns=(), runs=100),
    Case("Set_ti_er_ad_f5c", returns=(), runs=100),
]
