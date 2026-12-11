"""asw/aj/aj_anti.c against the assembly it replaced (aj_anti.a66).

The filter state and torques from small to saturating (so the 32-bit
filter sum, the mul32 product and every clamp meet both sides), the
gears 0-8 or random, the activation flags random with the inhibits mostly
off, speeds and thresholds around their limits (set in calibration).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b163267"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def word(rng):
    return rng.choice((0, 1, -1, 0x7FFF, -0x8000, 0x1FF, -0x200, rng.randint(-0x400, 0x400),
                       rng.getrandbits(16)))


def inputs(rng):
    nmax, nmin = rng.getrandbits(16), rng.getrandbits(16)
    v = {ram(n): w(word(rng)) for n in (
        "tqi_fast", "tq_loss", "n_dif_ref_aj", "n_ref_aj_lo", "n_ref_aj_sword_1_", "n_dif_ref_aj_x1", "n_dif_ref_aj_x2",
        "n_dif_ref_lpf_aj_y1", "n_dif_ref_lpf_aj", "n_dif_aj", "n_C93C")}
    v.update({ram("gr_at"): b(rng.choice((0, 1, 4, 8, rng.getrandbits(8)))),
              ram("gr_mt"): b(rng.choice((0, 3, 7, 8, rng.getrandbits(8)))),
              ram("n_32"): b(rng.getrandbits(8)),
              ram("lv_act_aj_5_prev"): b(rng.choice((0, 1))), ram("t_pas_aj_dly"): b(rng.choice((0, 0, 1, 2))),
              ram("aj_act_max_end"): b(rng.choice((0, 0, 1))), ram("lv_act_aj_1_prev"): b(rng.choice((0, 1))),
              ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & ~(1 << 11) if rng.random() < 0.85
                                                  else rng.getrandbits(16)),
              "cal": {cal("c_fil_aj_inp_0"): w(word(rng)), cal("c_fil_aj_inp_1"): w(word(rng)),
                      cal("c_fil_aj_inp_2"): w(word(rng)), cal("c_fil_aj_out_1"): w(word(rng)),
                      cal("c_fil_aj_out_2"): w(word(rng)),
                      cal("c_tq_dif_aj_max_thd"): w(rng.randint(0, 0x4000)),
                      cal("c_tq_dif_aj_min_thd"): w(-rng.randint(0, 0x4000)),
                      cal("c_n_thd_max_aj"): w(nmax), cal("c_n_thd_min_aj"): w(nmin),
                      cal("c_mod_aj_act"): b(rng.choice((0, 1, 2, 3, 4, 5))),
                      cal("lc_aj_inh_dt"): b(rng.choice((0, 1))), cal("lc_aj_inh_at"): b(rng.choice((0, 1)))}})
    for n in ("lv_act_aj", "abs_def", "lv_cam_err", "lv_dur_igc_0_err", "lv_er_carb_b4", "lv_ch", "lv_asr_req",
              "lv_iga_tra_knk", "lv_cdn_diag_vs_plaus", "lv_dc_rbm"):
        v[ram(n)] = w(rng.getrandbits(16) & rng.getrandbits(16))
    return v


TESTS = [Case("Calc_AntiJerk_Filt", inputs, returns=(), runs=8000),
         Case("Calc_Act_AJ", inputs, returns=(), runs=5000)]
