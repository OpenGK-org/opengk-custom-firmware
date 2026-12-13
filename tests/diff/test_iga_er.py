"""asw/iga/iga_er.c against the assembly it replaced (asw/iga/iga_er.a66).

The inputs are the roughness words and bytes (signed, near the byte and
saturation edges), the segment number (mostly 0-3), the per-segment
arrays at 0C538H-0C55FH, the flag words and the calibration; the maps
are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("fac_tq_req_clu", "iga_er_ad_cor_dly_ctr", "er_std_av_sword_1_", "er_std_av_lo", "maf_word",
         "lamb_er_ad_mem", "er_av", "drv1_er", "drv1_er_stnd", "drv1_er_seg_dly_ctr",
         "lv_lam_fd2c", "lv_ct", "lv_carb_err", "lv_err_tps_det", "lv_act_diagcps",
         "lv_cdn_diag_maf_dif_ch_int")
BYTES = ("iga_er_ad_mem", "iga_er_ad_clc", "iga_er_ad_cor", "fac_iga_er_ad_tco", "iga_er_ad_add",
         "iga_er_ad_lim", "tco", "n_32")
CAL_B = ("c_drv1_er_seg_dly_dec", "c_er_dif_max_crlc", "c_er_fac_neg", "c_er_fac_pos",
         "c_er_stnd_crlc", "c_iga_er_ad_cor_dec", "c_iga_er_ad_lgrd")


def inputs(rng):
    v = {0xC538: rng.randbytes(0x28)}
    for n in WORDS:
        w = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF)) if rng.random() < 0.2 else rng.getrandbits(rng.choice((6, 12, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 0x7F, 0x80, 0x81, 0xFF, 40, 41, rng.getrandbits(8)))])
    v[ram("seg_nr_er")] = bytes([rng.choice((0, 1, 2, 3, 0, 1, 2, 3, rng.getrandbits(4)))])
    c = {}
    for n in CAL_B:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x7F, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("c_fac_tq_req_clu_is_hys", "c_iga_er_ad_cor_dly", "c_er_std_av_ini"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_FacTqReqClu_Hys", 1000), ("Calc_IGA_ER_Adapt", 6000), ("Lookup_IGA_ER_Ad_Fac", 200),
          ("Reset_iga_er_ad_add", 30), ("Calc_ER_Std", 6000), ("Reset_ER_Std_Av", 30))]
