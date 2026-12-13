"""asw/stuck/stuck_temp.c (was asw/vs/vs_max.c) against the assembly it replaced (vs_max.a66).

The temperatures sit near the calibrated limits (random calibration too),
the flags random; the DTC records run on random RAM with the freeze-frame
list (0C3DBH) below 60h entries of the DTC table (see comm_record).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ac5db36"     # last commit with the assembly version

TEMPS = ("toil_stop", "tco_stop", "toil_mes", "tia_mes", "tco_mes", "tco_st")
CAL = ("c_toil_stop_min_stuck_rng", "c_tco_stop_min_stuck_rng", "c_toil_mes_max_stuck_rng",
       "c_tia_mes_max_stuck_rng", "c_tco_mes_diag_stuck_rng", "c_t_dly_tco_sub")


def b(rng):
    return bytes([rng.choice((0, 1, 0x40, 0x60, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))])


def inputs(rng):
    v = {ram(n): b(rng) for n in TEMPS}
    v[0xC3DB] = bytes(rng.randrange(0, 0x60) for _ in range(5))
    for n in ("lv_n_max_isa_err", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_conf_mis", "lv_cam_err"):
        x = rng.getrandbits(16)
        if rng.random() < 0.5:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    c = {}
    for n in CAL:
        if rng.random() < 0.4:
            c[cal(n)] = b(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Init_Diag_Temp_Stuck", 1000), ("SetBits_lv_n_max_isa_err", 50),
          ("Set_lv_n_max_isa_err", 500), ("Init_TCO_Sub", 500), ("Diag_DTC_TCO_Rat", 5000))]
