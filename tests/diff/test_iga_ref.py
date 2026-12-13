"""asw/iga/iga_ref.c against the assembly it replaced (iga_ref.a66):
speeds, loads, temperatures and the lambda set point random (the
firmware's own maps and curves), the corrections near the clamps, after
start or not."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version


def b(rng):
    return bytes([rng.getrandbits(8)])


def inputs(rng):
    ast = rng.getrandbits(16) | (1 << 6) if rng.random() < 0.85 else rng.getrandbits(16) & ~(1 << 6)
    return {ram("lv_ast"): ast, ram("n_32"): b(rng), ram("maf_word_byte_1_"): b(rng), ram("tia"): b(rng),
            ram("tco"): b(rng), ram("lamb_sp"): rng.getrandbits(16),
            ram("iga_ref"): bytes([rng.choice((0, 1, 0xFE, 0xFF, rng.getrandbits(8)))]),
            ram("iga_ref_cor_ext"): b(rng), ram("iga_ref_temp_cor"): b(rng), ram("iga_ref_vvt_cor"): b(rng),
            ram("fac_iga_ref_temp"): b(rng), ram("fac_iga_bas_temp"): b(rng)}


TESTS = [
    Case("Calc_IGA_Ref", inputs, returns=(), runs=2000),
    Case("Calc_IGA_Ref_Cor", inputs, returns=(), runs=2000),
    Case("Calc_IGA_TempFac", inputs, returns=(), runs=1500),
    Case("Calc_IGA_Temp_Cor", inputs, returns=(), runs=2000),
    Case("Set_iga_ref_cor", returns=(), runs=100),
]
