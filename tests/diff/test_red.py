"""asw/red.c against the assembly it replaced (red.a66).

The factors are near 40h and the calibrated limits (random calibration at
times); the voltages and speed near their thresholds; the flags random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5762138"     # last commit with the assembly version

FAC = ("fac_ch_red_at", "fac_ch_red_dri", "fac_ch_red_cor", "fac_ch_red_acin")
CAL = ("c_fac_ch_red_acin", "c_fac_ch_red_at", "c_fac_ch_red_dri", "c_fac_ch_red_lgrd",
       "c_vb_h_diag", "c_vb_l_diag", "c_vs_min_vb_diag")


def b(rng):
    return bytes([rng.choice((0, 1, 0x30, 0x3F, 0x40, 0x41, 0x80, 0xFF, rng.getrandbits(8)))])


def inputs(rng):
    v = {ram(n): b(rng) for n in FAC + ("vb", "vs", "tia")}
    v[ram("amp")] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("lv_ch", "abs_def", "state_out_fault", "can_fd58", "lv_cdn_diag_maf_dif_ch_int", "lv_pl",
              "lv_can_bus_off_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in CAL:
        if rng.random() < 0.3:
            c[cal(n)] = b(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Reset_fac_ch_red_fd6", inputs, returns=(), runs=50),
         Case("Calc_Fac_CH_Red", inputs, returns=(), runs=5000),
         Case("Diag_DTC_dd63a", inputs, returns=(), runs=3000)]
