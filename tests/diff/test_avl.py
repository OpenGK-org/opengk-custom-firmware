"""asw/avl.c against the assembly it replaced (avl.a66): the inputs random
or at the edges where the saturating adds, the multiplies and the divisions
clip (the firmware's own maps)."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version
EDGES = (0, 1, 0x7FFF, 0x8000, 0xFFFF, 0x100, 0x800)
NAMES = ("n_C93C", "ar_red_ad_fac_cor", "ar_red_dif_i_rel_mmv", "ar_red_bas_thr_ivs", "ar_red_ad_add",
         "maf_mdl_con_1", "eff_vol_slop", "prs_up_thr_ivs", "eff_vol_ofs", "maf_word", "prs_up_thr_max")


def inputs(rng):
    return {ram(n): rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(rng.choice((8, 12, 16)))
            for n in NAMES}


TESTS = [
    Case("Calc_AR_Red_Avl", inputs, returns=(), runs=2000),
    Case("Calc_MAF_Max_Tot", inputs, returns=(), runs=1000),
]
