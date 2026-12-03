"""asw/knks.c against the assembly it replaced (knks.a66).

cyl_id_knk 0-3 mostly (so the sensor selection 0AH and the DTC on
cylinder 0 both occur), sometimes random (the variable shift keeps the
count's low 4 bits); Diag_Knks_Dyw's sensor index in R12 0, 1 or random.
The knock signal and reference (0CBF2H, 0FBB4H), the per-sensor values
(0CC1CH.., 0C31CH..) and the limits drawn around each other; the flag
words random. The DTC record runs as it is on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "9e02bb5"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    cyc, dyw, vint = rng.getrandbits(8), rng.getrandbits(12), rng.getrandbits(16)
    nlmin = rng.getrandbits(8)
    nlmax = min(255, nlmin + rng.getrandbits(7))
    v = {ram("cyl_id_knk"): b(rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8)))),
         "R12": rng.choice((0, 0, 1, rng.getrandbits(8))),
         0xCBF2: b"".join(w(rng.getrandbits(16)) for _ in range(6)),
         0xFBB4: b"".join(w(rng.getrandbits(16)) for _ in range(6)),
         0xCC1C: b"".join(w(rng.choice((dyw, dyw + 1, vint - rng.getrandbits(8), rng.getrandbits(16))))
                          for _ in range(4)),
         0xC31C: bytes(rng.choice((cyc, cyc - 1, 5, 6, 0, rng.getrandbits(8))) & 0xFF for _ in range(4)),
         ram("maf_word"): w(rng.getrandbits(16)), ram("n_32"): b(rng.getrandbits(8)),
         ram("crank_tim_6"): b(rng.choice((0, 0, 0, 1))), ram("cam_err_lih"): b(rng.choice((0, 0, 0, 1))),
         ram("lv_knk_c2fa"): b(rng.choice((0, 0, 0, 1))),
         "cal": {cal("c_cycnr_knks_diag"): b(cyc), cal("c_dyw_min_knks_diag"): w(dyw),
                 cal("c_v_int_knks_diag"): w(vint), cal("c_nl_min_diag"): b(nlmin),
                 cal("c_nl_max_diag"): b(nlmax),
                 cal("c_maf_min_knks_diag"): w(rng.choice((0, rng.getrandbits(16)))),
                 cal("c_n_min_knks_diag"): b(rng.choice((0, rng.getrandbits(8))))}}
    for n in ("lv_knks_1_err_dyw", "lv_cam_ad_avl_nvmy_ivvt", "lv_pl", "lv_dur_igc_0_err"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Diag_Knks_Cond", inputs, returns=(), runs=5000),
         Case("Diag_Knks_Dyw", inputs, returns=(), runs=8000),
         Case("Set_Knks_Err_Dyw", inputs, returns=(), runs=2000),
         Case("Diag_Knks_SetDTC", inputs, returns=(), runs=2000)]
