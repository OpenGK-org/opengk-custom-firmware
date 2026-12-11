"""asw/ivs.c against the assembly it replaced (ivs.a66): the MAF set point,
pressures, model parameters and adaptations random or at their edges (the
firmware's own maps and curves); the manifold pressure at or above the
upstream one sometimes."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "1e521a8"     # last commit with the assembly version
EDGES = (0, 1, 0x7FFF, 0x8000, 0xFFFF)
NAMES = ("maf_sp", "n_C93C", "amp", "amp_mdl_dif_i_mmv", "eff_vol_ofs", "eff_vol_slop", "map_egr",
         "maf_mdl_con_1", "ar_red_ad_add", "ar_red_ad_fac_cor", "ar_red_dif_i_rel_mmv", "ar_red_bas_thr_ivs",
         "maf_min_cor", "maf_max_cor", "opg_mdl_ivs", "opg_sp_lim_isa")


def inputs(rng):
    return {ram(n): rng.choice(EDGES) if rng.random() < 0.15 else rng.getrandbits(rng.choice((8, 12, 16)))
            for n in NAMES}


TESTS = [
    Case("Calc_AirPath_Sp", inputs, returns=(), runs=2500),
    Case("Reset_IVS_Mdl", returns=(), runs=100),
]
