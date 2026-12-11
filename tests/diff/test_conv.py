"""asw/conv.c against the assembly it replaced (asw/conv.a66).

The converter state machine runs from every state (0-3 and others) with
the delay and anti-jerk counters near 0, the torques near each other and
the sign edges, the flag words random; the switches and ramps random
calibration. The maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("t_ast", "tqi_req_tra", "tq_add_ch", "tq_add_req_act", "tq_add_req_act_fil_ch",
         "tq_conv", "n_tur_conv", "n_sp_is", "tq_dif_is_ad_conv", "st_tq_conv", "tq_conv_step",
         "lv_ch", "lv_cdn_diag_maf_dif_ch_int", "abs_def", "lv_act_aj", "lv_asr_req")
BYTES = ("tco_st", "fac_ch_red", "n_32", "t_tq_conv_tra", "gr_at", "vs", "toil_gb", "toil")
EDGES = (0, 1, 2, 0x7FFF, 0x8000, 0x8001, 0xFFFF)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(rng.choice((6, 12, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.getrandbits(8)])
    v[ram("st_tq_conv_sm")] = bytes([rng.choice((0, 1, 2, 3, 0, 1, 2, 3, 4, 0xFF))])
    for n in ("tq_conv_dly", "tq_conv_aj_ctr"):
        v[ram(n)] = bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))])
    if rng.random() < 0.3:      # the converter load near its target
        t = rng.getrandbits(12)
        v[ram("tq_conv")] = t.to_bytes(2, "little")
        v[ram("st_tq_conv")] = (t + rng.randrange(-5, 5) & 0xFFFF).to_bytes(2, "little")
    c = {}
    for n in ("c_vs_min_n_tur_conv_etcu", "lc_n_tur_conv_etcu_act", "lc_toil_gb_etcu_act"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    for n in ("c_tq_add_ch_fil_lgrd", "c_tq_add_ch_lgrd"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x100, 0x7FFF, 0xFFFF)).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_AJ_Act_Max_End", 20), ("Calc_TQ_Add_CH", 3000), ("Reset_tq_conv_036", 20),
          ("Calc_TqConverter", 8000))]
