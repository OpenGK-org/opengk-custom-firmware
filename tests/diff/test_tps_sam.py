"""asw/tps/tps_sam.c against the assembly it replaced (tps_sam.a66).

The throttle bytes near each other (rising, falling, equal) and the
limits, the adaptation word and the raw ADC random, the flag words
random; the maps are the image's and the callees run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e2cf177"     # last commit with the assembly version


def b(rng, base=None):
    if base is not None and rng.random() < 0.6:
        return max(0, min(255, base + rng.randrange(-30, 31)))
    return rng.choice((0, 1, 0x10, 0x20, 0x80, 0xE0, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    t = b(rng)
    v = {ram("tps"): bytes([t])}
    for n in ("lv_tps_f4b9", "lv_tps_f4ba", "lv_tps_f4bb", "lv_tps_f4bc", "tps_mes_diag", "tps_sub_diag"):
        v[ram(n)] = bytes([b(rng, t)])
    v[ram("n_32")] = bytes([b(rng)])
    for n in ("tps_ad_mmv_is", "lv_tps_fa7e", "tps_av", "n_C93C", "lam_bank_1_lam_up_lam_up_carrier"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("lv_err_tps_det", "lv_ct", "lv_conf_mis"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_n_min_fl", "c_tps_grd_bol_rpl", "c_tps_grd_min_pu", "c_tps_hys_fl", "c_tps_is", "c_tps_max_is",
              "c_tps_sub_is"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([b(rng)])
    for n in ("c_tps_av_hys_neg", "c_tps_av_hys_pos"):
        if rng.random() < 0.3:
            c[cal(n)] = rng.choice((0, 1, 0x40, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TPS_ErrSubst", 1000), ("Acq_TPS", 2000), ("Calc_TPS_Av", 4000), ("Calc_TPS_Seg", 500),
          ("Calc_TPS_GRD_SAM", 6000))]
