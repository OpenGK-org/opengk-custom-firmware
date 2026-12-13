"""asw/cyl.c against the assembly it replaced (cyl.a66).

case_sel_cyl 0-3 or random, the step and cylinder counts around their
wraps (4, 8), the anti-jerk hold 0, 1 or random; the power-latch and
load-change flags random so every case is chosen and left; speed
gradient, speed difference, throttle and air mass around their limits
(set in calibration); the enables 0 or 1. Calc_Inj_Pattern (slv_mec.c)
runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "723bd99"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    grd, dif, tps, maf = rng.randint(-60, 60), rng.randint(-500, 500), rng.getrandbits(8), rng.getrandbits(16)
    v = {ram("case_sel_cyl"): b(rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8)))),
         ram("ctr_sel_cyl_step"): b(rng.choice((0, 3, 4, rng.getrandbits(8)))),
         ram("nr_sel_cyl"): b(rng.choice((1, 7, 8, 9, rng.getrandbits(8)))),
         ram("t_fcut_aj"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))),
         ram("nr_pat"): b(rng.getrandbits(4)), ram("nr_pat_sel_cyl"): b(rng.getrandbits(4)),
         ram("gr_mt"): b(rng.getrandbits(3)),
         ram("n_grd"): b(rng.choice((grd, grd + 1, rng.getrandbits(8)))),
         ram("n_dif_cor"): w(rng.choice((dif, dif - 1, rng.getrandbits(16)))),
         ram("tps_grd_abs"): b(rng.choice((tps, tps - 1, rng.getrandbits(8)))),
         ram("maf_word"): w(rng.choice((maf, maf - 1, rng.getrandbits(16)))),
         "cal": {cal("c_n_grd_min_sel_ris"): b(grd), cal("c_n_dif_max_sel_ris"): w(dif),
                 cal("c_tps_grd_max_sel_rpl"): b(tps), cal("c_maf_max_sel_rpl"): w(maf),
                 cal("lc_ena_fcut_aj"): b(rng.choice((0, 1))), cal("lc_inh_dt_pu"): b(rng.choice((0, 1))),
                 cal("c_nr_sel_cyl_1"): b(rng.randint(1, 8)), cal("c_nr_sel_cyl_2"): b(rng.randint(1, 8)),
                 cal("c_nr_sel_cyl_3"): b(rng.randint(1, 8))}}
    for n in ("lv_dc_rbm", "lv_pl", "lv_cdn_diag_maf_dif_ch_int", "abs_def", "lv_ch", "lv_ecu_stat", "lv_iga_tra_knk"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        x = int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little") & ~(1 << 11)
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(x)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~(1 << 4))
        v[ram("lv_ecu_stat")] = w(int.from_bytes(v[ram("lv_ecu_stat")], "little") | (1 << 9))
    return v


TESTS = [Case("Calc_Cyl_Select_Seq", inputs, returns=(), runs=2000),
         Case("Calc_Cyl_Select_Case", inputs, returns=(), runs=2000),
         Case("SeqFuelCut_CylSel", inputs, returns=(), runs=10000)]
