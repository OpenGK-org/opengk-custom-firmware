"""asw/driv.c against the assembly it replaced (asw/driv.a66).

The inputs are the RAM variables and flag words the functions read (near
the saturation and comparison edges) and the calibration thresholds; the
maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("n_C93C", "pv_av_h", "n_fil_driv", "fac_slop_driv", "eff_iga_bas_cor",
         "eff_lamb_bas_cor", "maf_min_cor", "tq_loss_req_clu", "tq_min_clu", "tq_max_clu",
         "tqi_bas", "tq_loss", "maf_max_cor", "eff_tot_bas", "fac_tq_req_tqi_bas",
         "lv_act_cle_slv_ivvt", "abs_def", "lv_err_tps_det")
BYTES = ("toil", "tco", "tmag_ivvt_idx", "vs", "n_32", "tmag_ivvt")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000, 0xC000)
CAL_W = ("c_fac_slop_driv_dec", "c_fac_slop_driv_inc", "c_fac_tq_req_tqi_bas_min",
         "c_fac_tqi_min_maf", "c_pv_thd_fac_tq_req_red", "c_pv_thd_fac_tq_req_tps_lih",
         "c_tqi_fac_fl")
CAL_B = ("c_fil_n_driv", "c_vs_thd_max", "c_vs_thd_min", "lc_inh_fac_tq_req_driv_at")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.25 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.getrandbits(8)])
    c = {}
    for n in CAL_W:
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 2, 0x8000, rng.getrandbits(16))).to_bytes(2, "little")
    for n in CAL_B:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TMag_IVVT", 300), ("Calc_TMag_IVVT_Slv", 1000),
          ("Calc_Fac_TQ_Req_TPS", 5000), ("Calc_TQI_Max", 1000))]
