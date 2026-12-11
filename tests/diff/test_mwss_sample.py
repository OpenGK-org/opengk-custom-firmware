"""asw/mwss/mwss_sample.c against the assembly it replaced (mwss_sample.a66).

The sample counter is often 0/1, vs 0 or not, the minimum/maximum near
the new sample and the thresholds (random calibration too); the DTC
records run on random RAM with the freeze-frame list (0C3DBH) below 60h
entries of the DTC table (see comm_record).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ac5db36"     # last commit with the assembly version


def b(rng):
    return bytes([rng.choice((0, 1, 0x40, 0x80, 0xC0, 0xFF, rng.getrandbits(8)))])


def inputs(rng):
    v = {ram("adc_mwss"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("nr_mwss_diag_sample"): bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))]),
         ram("vs"): bytes([rng.choice((0, 0, 5, rng.getrandbits(8)))]),
         ram("t_heal_mwss"): rng.choice((0, 1, rng.getrandbits(16))).to_bytes(2, "little"),
         0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5))}
    for n in ("v_max_mwss_diag", "v_min_mwss_diag", "v_dif_max_mwss_diag"):
        v[ram(n)] = b(rng)
    for n in ("lv_ecu_stat", "lv_err_pres_mwss", "lv_cam_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_v_thd_mwss", "c_v_thd_min_mwss", "c_v_thd_max_mwss", "c_vs_min_mwss_cnl"):
        if rng.random() < 0.4:
            c[cal(n)] = b(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Diag_MWSS", inputs, returns=(), runs=6000),
         Case("Reset_MWSS_Diag", inputs, returns=(), runs=300)]
