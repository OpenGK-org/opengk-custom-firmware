"""asw/map.c against the assembly it replaced (asw/map.a66).

Both functions are near (maf_variables.a66 calls them with CALLA): the
harness calls them near (Case.near). The inputs are the model's words,
from small to saturating (so both scalings of Acq_AMP_Mes run), and
lv_pl; Calc_AirCharge_Model ends in the custom boost estimate, which is
the same code in both images.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("ar_red", "maf_mdl_con_1", "maf_fac_ofs", "maf_egr_con_1", "maf_fac_ofs_egr",
         "maf_fac_slop_egr", "maf_fac_slop", "eff_vol_slop", "t_seg_av", "maf_mdl_con_0",
         "prs_up_thr", "prs_ex", "eff_vol_ofs", "map_drv1", "map", "pq", "pq_egr", "n_C93C",
         "maf_con_thr", "maf_con_egr", "maf_con_seg", "map_egr", "map_egr_drv1", "map_drv1_prev", "lv_pl")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice((0, 1, 0xFFFF, 0x8000, 0x7FFF)) if rng.random() < 0.15 else \
            rng.getrandbits(rng.choice((6, 10, 13, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    v[ram("pred_fac")] = bytes([rng.getrandbits(8)])
    if rng.random() < 0.4:
        v["cal"] = {cal("c_pq_thd"): rng.choice((0, 0x8000, 0xF000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")}
    return v


TESTS = [Case("Acq_AMP_Mes", inputs, returns=(), runs=6000, near=True),
         Case("Calc_AirCharge_Model", inputs, returns=(), runs=6000, near=True)]
