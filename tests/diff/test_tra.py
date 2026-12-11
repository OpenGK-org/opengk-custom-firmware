"""asw/tra.c against the assembly it replaced (tra.a66).

The transient's state (0-2, or another) and range (1-3, or another); the
request, the transient and its start value around each other and the
range thresholds (set in calibration, increasing), including on them; the
speed gradient around its thresholds; the first-gear launch conditions
mostly met in some runs; the flags random, the inhibit switch mostly off.
The pv_av factor and the time tables come from the calibration as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c92f403"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    th = sorted(rng.randint(-2000, 4000) for _ in range(4))
    up1, up2 = th[1], th[3]
    dn1, dn2 = th[0], th[2]
    pts = th + [rng.randint(-4000, 6000) for _ in range(3)]
    near = lambda: rng.choice(pts) + rng.randint(-2, 2) if rng.random() < 0.8 else rng.getrandbits(16)  # noqa: E731
    grd = rng.randint(-128, 127)
    v = {ram("tq_req_tra_state"): w(rng.choice((0, 1, 2, 0, 1, 2, rng.getrandbits(16)))),
         ram("tq_range"): w(rng.choice((1, 2, 3, 1, 2, 3, rng.getrandbits(16)))),
         ram("tq_req_clu"): w(near()), ram("tq_req_tra_clu"): w(near()), ram("tq_req_tra_old_clu"): w(near()),
         ram("tq_loss"): w(rng.choice((0, rng.randint(-3000, 3000), rng.getrandbits(16)))),
         ram("n_grd"): b(grd), ram("pv_av"): b(rng.getrandbits(8)), ram("n_32"): b(rng.getrandbits(8)),
         ram("gr_at"): b(rng.choice((1, 1, rng.getrandbits(8)))), ram("gr_mt"): b(rng.getrandbits(8)),
         ram("vs"): b(rng.getrandbits(8)), ram("tia"): b(rng.getrandbits(8)), ram("tco"): b(rng.getrandbits(8)),
         ram("amp"): w(rng.getrandbits(16)), ram("tps"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)),
         ram("maf_word_byte_1_"): b(rng.getrandbits(8)), ram("toil_mdl_lo"): rng.randbytes(4),
         "cal": {cal("c_tq_tra_thd_up_1"): w(up1), cal("c_tq_tra_thd_up_2"): w(up2),
                 cal("c_tq_tra_thd_down_1"): w(dn1), cal("c_tq_tra_thd_down_2"): w(dn2),
                 cal("c_n_grd_thd_neg"): b(rng.choice((grd, grd + 1, rng.getrandbits(8)))),
                 cal("c_n_grd_thd_pos"): b(rng.choice((grd, grd - 1, rng.getrandbits(8)))),
                 cal("c_n_grd_min_t_tra"): b(rng.choice((grd, grd - 1, rng.getrandbits(8)))),
                 cal("lc_tq_tra_inh"): b(rng.choice((0, 0, 0, 1))),
                 cal("c_toil_mdl_ini"): b(rng.getrandbits(8))}}
    launch = rng.random() < 0.3
    if launch:
        v["cal"].update({cal("c_vs_max_t_tra"): b(0xFF), cal("c_tia_max_t_tra"): b(0xFF),
                         cal("c_tco_min_t_tra"): b(0), cal("c_amp_min_t_tra"): w(0), cal("c_tps_min_t_tra"): b(0)})
        v[ram("vs")] = b(rng.randrange(255))
        v[ram("tia")] = b(rng.randrange(255))
        v[ram("tco")] = b(rng.choice((0, rng.randint(1, 255))))
        v[ram("amp")] = w(rng.randint(1, 0xFFFF))
        v[ram("tps")] = b(rng.randint(1, 255))
    if rng.random() < 0.2:
        # range 1 rising, one below its top with a step of 1 (lands on it)
        v[ram("tq_req_tra_state")] = w(1)
        v[ram("tq_range")] = w(1)
        v[ram("tq_req_tra_clu")] = w(up1 - 1)
        v[ram("tq_req_tra_old_clu")] = w(up1 - 1)
        v[ram("tq_req_clu")] = w(up1 + rng.randint(0, 1))
    for n in ("lv_carb_err", "lv_cdn_diag_maf_dif_ch_int", "abs_def", "lv_pl", "lv_asr_act", "lv_err_pres_mwss"):
        v[ram(n)] = w(rng.getrandbits(16))
    if launch and rng.random() < 0.5:
        # rising in range 3, automatic in first gear, the gradient past its minimum
        v[ram("tq_req_tra_state")] = w(1)
        v[ram("tq_range")] = w(3)
        v[ram("abs_def")] = w(int.from_bytes(v[ram("abs_def")], "little") | 0x10)
        v[ram("gr_at")] = b(1)
        v[ram("n_grd")] = b(rng.randint(-127, 127))
        v["cal"][cal("c_n_grd_min_t_tra")] = b(-128)
        # the launch table's values (as calibrated, the range-3 table's scaled)
        v["cal"][cal("ip_t_inc_tra_4_at") + 4] = rng.randbytes(44)
    return v


TESTS = [Case("Calc_TQ_Req_Tra", inputs, returns=(), runs=8000),
         Case("Calc_TQ_Tra_Ramp", inputs, returns=(), runs=8000),
         Case("Calc_TOil_Model", inputs, returns=(), runs=1000),
         Case("Init_TOil_Model", inputs, returns=(), runs=500)]
