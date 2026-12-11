"""asw/dyw.c against the assembly it replaced (asw/dyw.a66).

Calc_Lam_Dly_PI and ClrBits_Dfd6a_afc are near (lam_dly.a66 calls them
with CALLA), so the harness calls them near (Case.near), with R12 at a
random lambda bank structure in RAM. The other inputs are the RAM
variables and flag words, near the comparison edges, and the
calibration thresholds; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

BANK = 0xC600
WORDS = ("maf_word", "maf_kgh", "n_mmv_dyw", "n_C93C", "maf_mmv_dyw", "maf_int_dyw",
         "lv_lam_c744", "state_lam_ctl2", "lv_cam_ad_di_ivvt", "obd_sf", "state_lam_ctl")
BYTES = ("n_32", "maf_word_byte_1_", "t_dly_n_maf_dyw")
EDGES = (0, 1, 0x3FF, 0x7FFF, 0x8000, 0xFFFF, 0xFC01)
CAL_W = ("c_lam_mv_dyw", "c_maf_crlc_dyw", "c_maf_dyw", "c_maf_int_min_dly",
         "c_maf_int_min_dly_puc", "c_maf_int_min_dyw", "c_maf_lam_dly_p_max",
         "c_maf_lam_dly_p_min", "c_n_crlc_dyw", "c_n_dyw", "c_t_sum_t_dly_ad_done",
         "c_t_dly_i_max", "c_t_dly_i_min")
CAL_B = ("c_n_lam_dly_p_max", "c_n_lam_dly_p_min", "c_t_dly_n_maf_dyw")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 0xFE, 0xFF, rng.getrandbits(8)))])
    words = [rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(16)
             for _ in range(0x98 // 2)]
    v[BANK] = b"".join(w.to_bytes(2, "little") for w in words)
    v[ram("p_lam_bank1")] = BANK.to_bytes(2, "little")
    v["R12"] = BANK
    c = {}
    for n in CAL_W:
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for n in CAL_B:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [
    Case("Reset_Dc744_92e", inputs, returns=(), runs=50),
    Case("Calc_Lam_Dly_PI", inputs, returns=(), runs=5000, near=True),
    Case("ClrBits_Dfd6a_afc", inputs, returns=(), runs=100, near=True),
    Case("Calc_DynWatch_DYW", inputs, returns=(), runs=4000),
    Case("Calc_Lam_MV_Dyw", inputs, returns=(), runs=1000),
]
