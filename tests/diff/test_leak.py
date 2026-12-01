"""asw/leak.c against the assembly it replaced (leak.a66): both IUMPR
monitors (see test_noise.py) with their conditions' flags each set or
clear."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version

FLAGS = {ram("lv_act_diagcps"): (0, 1, 2), ram("lv_err_maf_tps_ratio_2"): (13, 14),
         ram("lv_cps_err"): (6, 12, 13), ram("lv_diagcp_cdn_nok"): (15,)}


def word(rng, bits):
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < 0.3:
            w |= 1 << b
    return w


def calc(kind):
    def gen(rng):
        cdn = rng.choice((0, 1, 2, rng.getrandbits(16), rng.getrandbits(8)))
        comp = (8 * cdn + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.6 else rng.getrandbits(16)
        sf = rng.getrandbits(16) | (1 << 13) if rng.random() < 0.85 else rng.getrandbits(16) & ~(1 << 13)
        v = {ram("obd_sf"): sf, ram("ctr_comp_rbm_leak_" + kind): comp, ram("ctr_cdn_rbm_leak_" + kind): cdn,
             ram("state_rbm_leak_" + kind): bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)])}
        for a, bits in FLAGS.items():
            v[a] = word(rng, bits)
        return v
    return gen


def state(kind):
    return lambda rng: {ram("state_rbm_leak_" + kind): bytes([rng.getrandbits(8)])}


TESTS = [
    Case("Calc_RBM_Leak_Small", calc("small"), returns=(), runs=3000),
    Case("Calc_RBM_Leak_Large", calc("large"), returns=(), runs=3000),
    Case("Set_state_rbm_leak_small_3d0", state("small"), returns=(), runs=100),
    Case("ClrBits_state_rbm_leak_small_3d6", state("small"), returns=(), runs=100),
    Case("Set_state_rbm_leak_large_46e", state("large"), returns=(), runs=100),
    Case("ClrBits_state_rbm_leak_large_474", state("large"), returns=(), runs=100),
]
