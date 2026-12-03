"""asw/wf.c against the assembly it replaced (wf.a66).

The reset gates (lv_pl bit 4, lv_cdn_diag_maf_dif_ch_int bit 11) mostly
clear; lv_carb_err bits 3/4, power up and its cut (lv_pl bits 1/2), idle
(cdn bit 14) and standstill random; tib against its last value (the
hysteresis) near and far; the stored masses, the filters' 32-bit
accumulators (positive, negative, small, saturating), the thresholds and
both segment counters (0, 1, random); the four-segment switches 0 or 1.
Calc_TIB runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8dc976e"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def acc(rng):
    x = rng.choice((0, 1, -1, 0x7FFFFFFF, -0x80000000, rng.getrandbits(20) - (1 << 19), rng.getrandbits(32)))
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def word(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(8), rng.getrandbits(12), rng.getrandbits(16)))


def inputs(rng):
    tib = rng.getrandbits(16)
    v = {ram("tib_prev_wf"): w(rng.choice((tib, tib + rng.randint(-300, 300), rng.getrandbits(16)))),
         ram("ti_fast_wf_acc_lo"): acc(rng), ram("ti_slow_wf_acc_lo"): acc(rng),
         0xC9B6: b"".join(w(word(rng)) for _ in range(8)),
         ram("seg_ctr_inh_wf"): w(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("seg_ctr_wf"): w(rng.choice((0, 1, rng.getrandbits(8), rng.getrandbits(16)))),
         ram("thd_dif_fast_wf"): w(word(rng)), ram("thd_dif_slow_wf"): w(word(rng)),
         ram("vs"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("n_32"): b(rng.getrandbits(8)), ram("tco"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)),
         "cal": {cal("lc_cyl_sel_fast"): b(rng.choice((0, 1))), cal("lc_cyl_sel_slow"): b(rng.choice((0, 1))),
                 cal("c_fac_wf_pu"): b(rng.getrandbits(8)), cal("c_fac_wf_puc"): b(rng.getrandbits(8)),
                 cal("c_ti_crlc_fast_wf_is"): b(rng.getrandbits(8)),
                 cal("c_seg_ctr_inh_neg_wf"): w(rng.getrandbits(8)), cal("c_seg_ctr_wf_ini"): w(rng.getrandbits(8))}}
    for n in ("lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_carb_err"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.85:
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~0x10)
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little") & ~0x800)
    return v


TESTS = [Case("Calc_TI_ADD_WF", inputs, returns=(), runs=8000),
         Case("Calc_WallFilm_Seg", inputs, returns=(), runs=500),
         Case("Calc_WallFilm_Seg_2", inputs, returns=(), runs=500),
         Case("Reset_WallFilm_TI", inputs, returns=(), runs=100),
         Case("Init_WF_SegCtr", inputs, returns=(), runs=100)]
