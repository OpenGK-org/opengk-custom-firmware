"""asw/knk/knk_maps.c against the assembly it replaced (knk_maps.a66).

The coolant temperature near the calibrated window; the four adaptation
maps (0F395H, 3CH bytes each) random, with the step random calibration at
times. Store_Knks_Gain_NVM's recorded source address (bl_exec_src_ptr) is
left out (compiler issue 36).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4e98b67"     # last commit with the assembly version


def inputs(rng):
    v = {ram("tco"): bytes([rng.choice((0, 0x40, 0x60, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))]),
         ram("diag_f890"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("diag_f892"): rng.getrandbits(16).to_bytes(2, "little")}
    c = {}
    for n in ("c_tco_min_ad2_knk", "c_tco_max_ad2_knk", "c_iga_ad1_inc_knk"):
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x60, 0x80, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_Fac_IGA_Max_Knk", inputs, returns=(), runs=2000),
         Case("Clamp_IGA_Knk_Maps", inputs, returns=(), runs=500),
         Case("Store_Knks_Gain_NVM", inputs, returns=(), runs=300, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),))]
