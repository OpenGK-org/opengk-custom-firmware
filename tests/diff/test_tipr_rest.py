"""asw/tipr/tipr_rest.c against the assembly it replaced (tipr_rest.a66).

The stop and current coolant temperatures near each other (FFh: no
stop), the flags and the restart timer random, the calibration at times
random; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cfa77"     # last commit with the assembly version


def b(rng):
    return rng.choice((0, 1, 0x40, 0x80, 0xC0, 0xFE, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    t = rng.getrandbits(8)
    v = {ram("tco"): bytes([t]),
         ram("tco_rest"): bytes([rng.choice((0xFF, t, (t + rng.randrange(-20, 21)) & 0xFF, b(rng)))]),
         ram("tmr_min_ecu_rest"): rng.choice((0, 0, 1, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("state_ivvt"): rng.choice((2, 2, 0, 0x102, rng.getrandbits(16))).to_bytes(2, "little")}
    for n in ("ti_as_0_", "soi_as", "vo_ratio", "maf_fac_alti_mmv", "pwl_dly_ctr"):
        v[ram(n)] = bytes([b(rng)])
    for n in ("lv_maf_trim", "lv_conf_mis", "n_C93C", "maf_word"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.4:
        c[cal("c_tco_dif_max_rest")] = bytes([b(rng)])
    if rng.random() < 0.4:
        c[cal("c_t_min_ecu_rest")] = rng.choice((0, 1, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_TI_St_Rest", inputs, returns=(), runs=5000),
         Case("Calc_TI_Cor_IVVT", inputs, returns=(), runs=3000)]
