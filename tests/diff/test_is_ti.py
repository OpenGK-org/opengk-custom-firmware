"""asw/is/is_ti.c against the assembly it replaced (is_ti.a66).

Each error bit alone or none (the correction enabled or not); the
diagnosis flags; the coolant temperature at start around its threshold;
the filtered value and the new one of each sign, equal or apart; the
filter factors and limits random (written into both images).
"""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version

ERR = {"lv_cam_err": (0, 1, 2, 3), "lv_dur_igc_0_err": (0, 1, 2, 3, 13, 14, 15),
       "lv_ecu_err": (0, 7, 8, 9, 10), "lv_cps_err": (0, 1, 5, 6), "lv_lam_lim_1_err": (3, 4, 11, 13)}


def calc(rng):
    v = {}
    one = rng.random() < 0.5
    pick = (rng.choice(list(ERR)), None)
    for name, bits in ERR.items():
        w = rng.getrandbits(16)
        for b in bits:
            w &= ~(1 << b)
        if one and name == pick[0]:
            w |= 1 << rng.choice(bits)
        v[ram(name)] = w
    cdn = rng.getrandbits(16) | (1 << 14) if rng.random() < 0.7 else rng.getrandbits(16)
    dc = rng.getrandbits(16) | (1 << 10) if rng.random() < 0.7 else rng.getrandbits(16)
    lim = rng.getrandbits(8)
    st = rng.getrandbits(8)
    v.update({
        ram("lv_cdn_diag_maf_dif_ch_int"): cdn, ram("lv_dc_rbm"): dc,
        ram("tco_st"): bytes([(lim + rng.randint(-1, 1)) & 0xFF]),
        ram("n_dif_cor"): rng.getrandbits(16), ram("tq_add_ch"): rng.getrandbits(16),
        ram("st_ti_is"): bytes([st]), ram("ti_is"): bytes([rng.getrandbits(8)]),
        "cal": {cal("c_tco_st_ti_is"): bytes([lim]), cal("c_ti_is_crlc_pos"): bytes([rng.getrandbits(8)]),
                cal("c_ti_is_crlc_neg"): bytes([rng.getrandbits(8)]), cal("c_ti_is_pos"): bytes([rng.getrandbits(8)]),
                cal("c_ti_is_mmv_min"): bytes([rng.getrandbits(8)])},
    })
    return v


TESTS = [
    Case("Calc_TI_IS", calc, returns=(), runs=3000),
    Case("Reset_TI_IS", returns=(), runs=100),
]
