"""asw/rbm/rbm_swt.c against the assembly it replaced (rbm_swt.a66): both
IUMPR monitors (see test_noise.py); bank 1's switch count (p_lam_bank1
pointed at a structure in RAM) around c_sum_vls_down_diag_min."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version
BANK = 0xC600


def flags(rng, bits):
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
        lim = rng.getrandbits(8)
        return {ram("obd_sf"): sf, ram("ctr_comp_rbm_" + kind): comp, ram("ctr_cdn_rbm_" + kind): cdn,
                ram("state_rbm_" + kind): bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)]),
                ram("lv_cat_diag_inh_1"): flags(rng, (7,)), ram("lv_cp_set_close"): flags(rng, (8,)),
                ram("p_lam_bank1"): BANK, BANK + 0x18A: bytes([(lim + rng.randint(-1, 1)) & 0xFF]),
                "cal": {cal("c_sum_vls_down_diag_min"): bytes([lim])}}
    return gen


def state(kind):
    return lambda rng: {ram("state_rbm_" + kind): bytes([rng.getrandbits(8)])}


TESTS = [
    Case("Calc_RBM_LS_Down_Swt", calc("ls_down_swt"), returns=(), runs=3000),
    Case("Calc_RBM_VLS_Down_Plaus", calc("vls_down_plaus"), returns=(), runs=3000),
    Case("Reset_state_rbm_ls_down_swt_ef0", state("ls_down_swt"), returns=(), runs=100),
    Case("ClrBits_state_rbm_ls_down_swt_efa", state("ls_down_swt"), returns=(), runs=100),
    Case("Reset_state_rbm_vls_down_plaus_f8a", state("vls_down_plaus"), returns=(), runs=100),
    Case("ClrBits_state_rbm_vls_down_plaus_f94", state("vls_down_plaus"), returns=(), runs=100),
]
