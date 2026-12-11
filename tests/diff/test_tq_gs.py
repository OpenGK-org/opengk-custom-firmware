"""asw/tq/tq_gs.c against the assembly it replaced (asw/tq/tq_gs.a66).

The inputs are the RAM variables and flag words the functions read (near
the saturation and comparison edges), the counter div_tq_min_clu and some
calibration; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("n_sp_is_ratio", "tq_conv", "tq_loss_req_clu", "amp", "tq_dif_i_is",
         "n_dif_st", "tq_st", "tq_loss", "tq_max_clu", "opg_av_isa", "tqi_req_tra",
         "tq_req_clu", "tqi_gs_req", "tq_min_clu_1", "tq_min_clu_2", "tq_min_req_pu",
         "lv_cdn_diag_maf_dif_ch_int", "lv_ast", "lv_pl", "lv_ch", "abs_def",
         "lv_asr_act", "lv_asr_req", "lv_lam_fd2c", "lv_fcut_fast")
BYTES = ("n_32", "tco", "tar_gc", "tqi_tcu_can", "maf_word_byte_1_", "div_tq_min_clu")
EDGES = (0, 1, 2, 3, 4, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0xF000, 0x1000, 0xFF)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.25 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        b = rng.choice((0, 1, 2, 3, 4, 0xFE, 0xFF)) if rng.random() < 0.4 else rng.getrandbits(8)
        v[ram(n)] = bytes([b])
    c = {}
    for n in ("c_n_dif_tq_st_1", "c_n_dif_tq_st_2"):
        if rng.random() < 0.5:
            c[cal(n)] = rng.randbytes(2)
    if rng.random() < 0.5:
        c[cal("lc_inh_pu_req")] = bytes([rng.choice((0, 1))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TQ_Min_Clu", 4000), ("Init_TQ_Lamb_Defaults", 100), ("Reset_Df748_14e", 300),
          ("Calc_TQI_Req_Driv", 1000), ("Reset_tqi_gs_slow_dec_196", 50),
          ("Calc_TQI_GS_FAST_DEC", 3000))]
