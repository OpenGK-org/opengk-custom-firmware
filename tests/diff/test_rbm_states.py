"""asw/rbm/rbm_states.c against the assembly it replaced (rbm_states.a66):
the snapshot over random RAM; the inhibit with each error bit alone or
none, the calibration 0 or not (written into both images), the counter
below, at and past 9."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version
LC_INH_DC_RBM = 0x9046B
ERR = {"lv_cam_err": (0, 2, 7, 8, 10, 11), "lv_amp_ad_rst": (15,), "lv_err_maf_tps_ratio_2": (0,)}


def inh(rng):
    v = {}
    pick = rng.choice(list(ERR)) if rng.random() < 0.5 else None
    for name, bits in ERR.items():
        w = rng.getrandbits(16)
        for b in bits:
            w &= ~(1 << b)
        if name == pick:
            w |= 1 << rng.choice(bits)
        v[ram(name)] = w
    v[ram("obd_sf")] = rng.getrandbits(16) | (1 << 13) if rng.random() < 0.85 else rng.getrandbits(16)
    v[ram("lv_cat_diag_inh_1")] = rng.getrandbits(16) & ~(1 << 14) if rng.random() < 0.8 else rng.getrandbits(16)
    v[ram("ctr_rbm_snapshot")] = bytes([rng.choice((0, 8, 9, 10, rng.getrandbits(8)))])
    v["cal"] = {LC_INH_DC_RBM: bytes([0 if rng.random() < 0.7 else rng.getrandbits(8)])}
    return v


TESTS = [
    Case("Set_Cat_Diag_Inh_2", inh, returns=(), runs=2000),
    Case("Snapshot_RBM_States", returns=(), runs=200),
]
