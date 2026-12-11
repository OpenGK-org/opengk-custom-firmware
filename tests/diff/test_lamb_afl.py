"""asw/lamb/lamb_afl.c against the assembly it replaced (lamb_afl.a66):
speeds, loads, temperatures and lambdas random or at the edges where the
saturating add and subtracts clip (the firmware's own maps and curves);
IVVT inhibited or not."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version
EDGES = (0, 1, 0x400, 0x7FFF, 0x8000, 0xFFFF)


def word(rng):
    return rng.choice(EDGES) if rng.random() < 0.3 else rng.getrandbits(16)


def inputs(rng):
    return {ram("n_32"): bytes([rng.getrandbits(8)]), ram("maf_word_byte_1_"): bytes([rng.getrandbits(8)]),
            ram("tco"): bytes([rng.getrandbits(8)]), ram("lamb_ref_add_tco"): word(rng),
            ram("lamb_mv"): word(rng), ram("lamb_sp"): word(rng), ram("lamb_mv_max"): word(rng),
            ram("lamb_sp_cp"): word(rng),
            ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt"): bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))])}


TESTS = [
    Case("Calc_Eff_Lamb", inputs, returns=(), runs=2000),
    Case("Calc_Lamb_Ref_Add_TCO", inputs, returns=(), runs=1000),
    Case("Calc_Cam_Sp_AFL", inputs, returns=(), runs=200),
    Case("Reset_Eff_Lamb", returns=(), runs=100),
]
