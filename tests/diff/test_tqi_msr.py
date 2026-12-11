"""asw/tqi/tqi_msr.c against the assembly it replaced (asw/tqi/tqi_msr.a66).

The inputs are the torque words (near the sign and saturation edges, so
the mixed signed/unsigned selections differ), the CAN bytes, the flag
words and the calibration; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("amp", "tqi_ref_lamb_scc", "eff_iga_min", "tqi_sp", "tqi_asr_fast", "tqi_asr_slow",
         "tqi_msr", "tq_msr_int", "n_sp_is", "n_C93C", "tqi_asr_req", "tqi_msr_req", "tq_loss",
         "t_msr", "tqi_add_act", "tqi_gs_slow_dec", "tqi_n_max", "tqi_min_req",
         "tqi_gs_slow_inc", "tqi_req_tra", "tqi_gs_fast_dec", "tqi_gs_fast_inc",
         "lv_pl", "lv_asr_act", "lv_asr_req", "lv_ecu_stat", "lv_dur_igc_0_err", "lv_cam_err",
         "lv_cps_err", "lv_cdn_diag_maf_dif_ch_int")
BYTES = ("n_32", "tco", "tqi_tcs_can", "tqi_msr_can", "vs")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0xFFFE)
FLAGS = ("lv_asr_req", "lv_dur_igc_0_err", "lv_cam_err", "lv_cps_err",
         "lv_cdn_diag_maf_dif_ch_int", "lv_asr_act")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.25 else rng.getrandbits(rng.choice((8, 14, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    for n in FLAGS:             # often mostly clear, so the long conditions pass
        if rng.random() < 0.5:
            w = rng.getrandbits(16) & rng.getrandbits(16) & rng.getrandbits(16) | 0x0090 * (n == "lv_asr_req")
            v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 0x7F, 0x80, 0xFE, 0xFF, rng.getrandbits(8)))])
    if rng.random() < 0.3:      # the two CAN values adding to FFh
        a = rng.getrandbits(8)
        v[ram("tqi_tcs_can")] = bytes([a])
        v[ram("tqi_msr_can")] = bytes([0xFF - a])
    c = {}
    for n in ("c_n_add_asr", "c_t_max_msr", "c_tq_msr_int_max", "c_tqi_bol_set_hys"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for n in ("c_vs_min_msr", "lc_inh_msr", "lc_tq_fast_ena", "lc_tq_iga_ena"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TQI_Min_Pu", 2000), ("Reset_tqi_req_slow_2d6", 50), ("Reset_tq_msr_int_306", 20),
          ("ClrBits_lv_asr_act_30e", 20), ("Calc_TQI_ASR_FAST", 3000), ("Calc_TQI_MSR", 5000),
          ("Calc_TQI_Req_MinMax", 4000))]
