"""asw/n_max.c (was asw/fcut.c) against the assembly it replaced (asw/fcut.a66).

The inputs are the RAM variables (speed, gradients, the limiter state,
often at the edges), the flag words and the calibration; the maps are the
image's. Reset_pv_av_h returns R4 (its caller reads RH4).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("tqi_n_max", "n_eng", "n_pred_max_lim", "n_max_thd", "n_dif_max_lim",
         "tq_n_max_dif_p", "tqi_req_tra", "tqi_n_max_ref", "tq_n_max_i_start", "tq_n_max_inp_i",
         "tqi_n_max_1", "tq_n_max_dif_i_hi", "tq_n_max_dif_i", "tqi_av", "tqi_n_max_2", "tps_av",
         "lv_act_cle_slv_ivvt", "abs_def")
BYTES = ("n_32", "n_grd", "n_grd_fil", "n_grd_fil_fil", "gear")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x7F00, 0x80FF)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 0x7F, 0x80, 0x81, 0xFF, rng.getrandbits(8)))])
    if rng.random() < 0.5:      # speed near the limit
        t = rng.randrange(0x1000, 0xF000)
        v[ram("n_max_thd")] = t.to_bytes(2, "little")
        v[ram("n_eng")] = (t + rng.randrange(-300, 300)).to_bytes(2, "little")
    c = {}
    for n in ("c_add_n_max_fcut", "c_crlc_n_grd_fil_1", "c_crlc_n_grd_fil_2",
              "c_tqi_max_pas", "c_tqi_n_max_inc"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.4:
        c[cal("c_n_grd_hys")] = bytes([rng.getrandbits(8)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Set_TQI_N_Max", inputs, returns=(), runs=20),
         Case("Calc_N_PRED_MAX_LIM", inputs, returns=(), runs=8000),
         Case("Reset_pv_av_h", inputs, returns=("R4",), runs=500)]
