"""asw/maf/maf_thr.c against the assembly it replaced (maf_thr.a66).

The accumulators are random with counts 0, small or random, and sums whose
quotient fits or overflows (DIVLU, the same in both); the MAF words, the
speed and the pulsation counter near the calibrated limits; the flags
random. The maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c852aec"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 0xFFFF, 0x8000, rng.randrange(0, 0x400), rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {}
    for p in ("maf_acc", "maf_acc2"):
        cnt = rng.choice((0, 1, 2, rng.randrange(1, 100), rng.getrandbits(16)))
        q = rng.choice((rng.randrange(0, 0x10000), rng.randrange(0x10000, 0x40000)))
        s = (q * cnt + rng.randrange(max(cnt, 1))) & 0xFFFFFFFF if rng.random() < 0.8 else rng.getrandbits(32)
        v[ram(p + "_cnt")] = cnt.to_bytes(2, "little")
        v[ram(p + "_lo")] = (s & 0xFFFF).to_bytes(2, "little")
        v[ram(p + "_hi")] = (s >> 16).to_bytes(2, "little")
    for n in ("maf_max", "maf_min", "maf_puls", "maf_dif", "n_C93C", "tps_seg", "tps_av", "opg_av_isa"):
        v[ram(n)] = w(rng)
    v[ram("ctr_maf_puls")] = bytes([rng.choice((0, 1, 2, 5, 0xFF, rng.getrandbits(8)))])
    for n in ("n_32", "tps"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    for n in ("lv_err_com_resp_imob", "lv_cam_err", "lv_maf_puls"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_ctr_maf_puls", "c_n_max_puls", "c_tps_min_puls"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([rng.choice((0, 1, 3, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("c_maf_dif_max", "c_maf_puls_hys"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Reset_ar_red_bas_thr_ivs_522", 50), ("Reset_ar_red_bas_thr_530", 1000),
          ("Calc_AR_Red_Bas_Thr", 500), ("Reset_MAF_Min_Max", 50), ("Acq_MAF_Mes", 5000),
          ("Detect_MAF_Puls", 6000))]
