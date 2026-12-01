"""asw/slv/slv_sid35.c against the assembly it replaced (slv_sid35.a66).

The start ignition angle over random speeds and coolant temperatures (the
firmware's own map), at start or not; the trip flag with the oil
temperature and battery voltage at, one off and far from their limits
(written into both images); ti_fac_cor small, 0 or random, the diagnosis
flag set or clear.
"""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version


def flag(rng, bit, p):
    w = rng.getrandbits(16) & ~(1 << bit)
    return w | (1 << bit) if rng.random() < p else w


def near(rng, v):
    return (v + rng.choice((-1, 0, 1, 0))) & 0xFF if rng.random() < 0.6 else rng.getrandbits(8)


def iga(rng):
    return {ram("n_C93C"): rng.getrandbits(16), ram("tco"): bytes([rng.getrandbits(8)]),
            ram("lv_pl"): flag(rng, 4, 0.7)}


def trip(rng):
    tmin, vmin, vmax = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)
    return {ram("toil"): bytes([near(rng, tmin)]), ram("vb"): bytes([near(rng, rng.choice((vmin, vmax)))]),
            "cal": {cal("c_toil_min_cle_slv_ivvt"): bytes([tmin]), cal("c_vb_min_cle_slv_ivvt"): bytes([vmin]),
                    cal("c_vb_max_cle_slv_ivvt"): bytes([vmax])}}


def lamb(rng):
    return {ram("ti_fac_cor"): rng.choice((0, 1, 0x40, 0x41, 0x80, rng.getrandbits(16))),
            ram("lv_cdn_diag_maf_dif_ch_int"): flag(rng, 11, 0.2)}


TESTS = [
    Case("Calc_IGA_ST_FF28", iga, returns=(), runs=1500),
    Case("Calc_IGA_St", iga, returns=(), runs=1500),
    Case("Set_lv_diag_trip_avl_ivvt", trip, returns=(), runs=2000),
    Case("Calc_maf_sp", returns=(), runs=100),
    Case("Calc_lamb_sp", lamb, returns=(), runs=2000),
    Case("KWP_SID35_RequestUpload", returns=(), runs=100),
]
