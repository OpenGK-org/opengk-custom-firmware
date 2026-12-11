"""asw/vo.c against the assembly it replaced (vo.a66): the cam calibration
and c_vo_min random (written into both images), the actual overlap above,
at and below the set point and the minimum, speeds and loads random (the
firmware's own maps); the flags set or clear."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "1e521a8"     # last commit with the assembly version


def b(rng):
    return bytes([rng.getrandbits(8)])


def flag(rng, bit, p):
    w = rng.getrandbits(16) & ~(1 << bit)
    return w | (1 << bit) if rng.random() < p else w


def inputs(rng):
    vmin = rng.randint(-0x40, 0x100) & 0xFFFF
    return {
        ram("lv_cdn_diag_maf_dif_ch_int"): flag(rng, 11, 0.1), ram("lv_ast"): flag(rng, 6, 0.85),
        ram("lv_err_tps_det"): flag(rng, 6, 0.5), ram("n_C93C"): rng.getrandbits(16),
        ram("maf_ivvt"): rng.getrandbits(16), ram("n_32"): b(rng), ram("amp"): rng.getrandbits(16),
        ram("maf_word_byte_1_"): b(rng),
        ram("vo_iga"): (vmin + rng.randint(-3, 3)) & 0xFFFF if rng.random() < 0.3 else rng.randint(-0x100, 0x200) & 0xFFFF,
        "cal": {cal("c_cam_op_in"): b(rng), cal("c_cam_op_ex"): b(rng), cal("c_cam_ini_in"): b(rng),
                cal("c_cam_ini_ex"): b(rng), cal("c_vo_min"): vmin.to_bytes(2, "little")},
    }


TESTS = [
    Case("Calc_VO_Sp", inputs, returns=(), runs=3000),
    Case("Calc_iga_bas_amp_cor", inputs, returns=(), runs=1000),
    Case("Set_iga_bas_amp_cor_73a", returns=(), runs=100),
]
