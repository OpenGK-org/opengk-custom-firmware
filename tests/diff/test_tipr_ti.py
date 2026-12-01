"""asw/tipr/tipr_ti.c against the assembly it replaced (tipr_ti.a66): the
heating flags and errors each set or clear, the inputs of the maps random
(the firmware's own); the injection phase calibration random, 0, single
bits and bits above 3 (written into both images)."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version


def flags(rng, bits, p=0.3):
    w = rng.getrandbits(16)
    for x in bits:
        w &= ~(1 << x)
        if rng.random() < p:
            w |= 1 << x
    return w


def heat(rng):
    return {ram("lv_ch"): flags(rng, (4,), 0.8), ram("lv_err_tps_det"): flags(rng, (2,), 0.15),
            ram("lv_iga_dif_max_er"): flags(rng, (11,), 0.15),
            ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (14,), 0.4),
            ram("maf_word"): rng.getrandbits(16), ram("n_32"): bytes([rng.getrandbits(8)]),
            ram("tco"): bytes([rng.getrandbits(8)]), ram("t_ast"): rng.getrandbits(16)}


def phase(rng):
    pick = lambda: rng.choice((0, 1, 2, 4, 8, 3, 0x10, 0x18, rng.getrandbits(8)))
    return {"cal": {cal("c_cyl_tipr_first_cam_high"): bytes([pick()]),
                    cal("c_cyl_tipr_first_cam_low"): bytes([pick()]),
                    cal("c_tooth_nr_tipr_first"): bytes([rng.getrandbits(8)]),
                    cal("c_tooth_nr_tipr_fol_ofs"): bytes([rng.getrandbits(8)])}}


TESTS = [
    Case("Calc_TI_CatHeat", heat, returns=(), runs=2500),
    Case("Calc_Cyl_InjPhase", phase, returns=(), runs=1500),
    Case("Reset_ti_ch_9f0", returns=(), runs=100),
    Case("Reset_TI_CH", returns=(), runs=100),
]
