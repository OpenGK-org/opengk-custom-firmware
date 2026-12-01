"""asw/ar/ar_kgh.c against the assembly it replaced (ar_kgh.a66).

The MAF words sit near each other and the reference (equal at times), the
step random calibration at times; the map inputs random. The flag words
random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4e98b67"     # last commit with the assembly version


def inputs(rng):
    base = rng.getrandbits(16)
    near = lambda: rng.choice((base, (base + rng.randrange(-40, 41)) & 0xFFFF, 0, 0xFFFF,
                               rng.getrandbits(16))).to_bytes(2, "little")
    v = {ram("maf_word"): near(), ram("maf_sp"): near(), ram("maf_tqi_ref"): near(),
         ram("n_C93C"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("tps_seg"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("maf_bas"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("fac_maf_trim"): bytes([rng.choice((0, 0x80, 0xFF, rng.getrandbits(8)))])}
    for n in ("lv_pl", "lv_amp_ad_rst", "lv_maf_puls", "lv_cam_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.4:
        c[cal("c_maf_tqi_ref_lgrd")] = rng.choice((0, 1, 10, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.4:
        c[cal("lc_maf_tqi_ref")] = bytes([rng.choice((0, 1))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_lv_cp_set_close_d074", 1000), ("Calc_MAF_Kgh_Fac", 3000), ("Calc_MAF_HB", 50),
          ("Calc_MAF_TQI_Ref", 6000))]
