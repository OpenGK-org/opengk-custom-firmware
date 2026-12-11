"""asw/gr.c against the assembly it replaced (gr.a66).

Manual gearbox mostly (abs_def bit 4 clear), the clutch-switch options
(lc_dt_cs_use, lc_gr_mt_cs_use, lc_clu_swi_hw) 0 or 1; the gear, the last
answers (gr_sub_prev, gr_mt_last) and the counters on and next to the calibrated
delays (set small), the speeds and the vehicle speed around their
limits, the gradient on both sides of 0 and its limits, the speed
difference to the reference and its change around the limits (from the
calibration's tables, or set). The tables are the calibration's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "bdb52e5"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    dly = [rng.choice((0, 1, 2, 3)) for _ in range(5)]
    gear = lambda: rng.choice((0, 1, 2, 3, 4, 5, rng.getrandbits(8)))  # noqa: E731
    vsmin = rng.getrandbits(8)
    grd = rng.randint(-128, 127)
    v = {ram("gr_mt"): b(gear()), ram("gr_sub"): b(gear()), ram("gr_sub_prev"): b(gear()), ram("gr_mt_last"): b(gear()),
         ram("gr_mt_prev"): b(gear()), ram("gear"): b(gear()),
         ram("t_plaus_gr"): b(rng.choice(dly + [rng.getrandbits(8)])),
         ram("t_not_plaus_gr"): b(rng.choice(dly + [rng.getrandbits(8)])),
         ram("t_gr_chg_lim"): b(rng.choice(dly + [rng.getrandbits(8)])),
         ram("t_dt_trans"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("t_dt_is_shift"): w(rng.choice((0, 1, 2, 3, rng.getrandbits(16)))),
         ram("t_pv_av_gr_sub"): w(rng.choice((0, 1, 2, 3, rng.getrandbits(16)))),
         ram("t_n_rise_gear_shift"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("vs"): b(rng.choice((vsmin, vsmin + 1, vsmin - 1, rng.getrandbits(8)))),
         ram("vs_word"): w(rng.choice((0, rng.getrandbits(16), rng.getrandbits(8)))),
         ram("n_C93C"): w(rng.getrandbits(16)), ram("n_32"): b(rng.getrandbits(8)),
         ram("n_grd"): b(rng.choice((grd, -grd, 0, rng.getrandbits(8)))),
         ram("pv_av"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("maf_word"): w(rng.getrandbits(16)), ram("toil"): b(rng.getrandbits(8)),
         ram("tqi_req_driv"): w(rng.getrandbits(16)),
         ram("n_dif_ref_lpf_aj"): w(rng.choice((rng.randint(-300, 300), rng.getrandbits(16)))),
         ram("n_dif_ref_lpf_aj_prev"): w(rng.choice((rng.randint(-300, 300), rng.getrandbits(16)))),
         ram("n_vs_ratio_fil"): w(rng.getrandbits(16)), ram("n_gear_shift_beg"): w(rng.getrandbits(16)),
         ram("can_gear_tcu"): b(rng.getrandbits(8)),
         "cal": {cal("c_gear_dly_1"): b(dly[0]), cal("c_gear_dly_2"): b(dly[1]), cal("c_gear_dly_3"): b(dly[2]),
                 cal("c_gear_dly_4"): b(dly[3]), cal("c_gear_dly_5"): b(dly[4]),
                 cal("c_vs_min_dt"): b(vsmin),
                 cal("c_n_grd_gear_max"): b(rng.choice((abs(grd), abs(grd) - 1, rng.getrandbits(7)))),
                 cal("c_n_grd_gear_min"): b(rng.choice((abs(grd), abs(grd) - 1, rng.getrandbits(7)))),
                 cal("c_n_grd_min_dt"): b(rng.choice((grd, grd - 1, rng.getrandbits(8)))),
                 cal("c_n_grd_min_dt_puc"): b(rng.choice((grd, grd - 1, rng.getrandbits(8)))),
                 cal("c_t_dt_trans_puc"): b(rng.randrange(4)), cal("c_t_dt_trans_max"): b(rng.randrange(4)),
                 cal("c_t_dt_is_shift"): w(rng.randrange(4)), cal("c_t_pv_av_gr_sub"): w(rng.randrange(4)),
                 cal("c_n_dif_ref_lpf_aj_grd_max"): w(rng.randint(-100, 100)),
                 cal("c_n_dif_ref_lpf_aj_grd_min"): w(rng.randint(-100, 100)),
                 cal("lc_dt_cs_use"): b(rng.choice((0, 0, 1))), cal("lc_gr_mt_cs_use"): b(rng.choice((0, 0, 1))),
                 cal("lc_clu_swi_hw"): b(rng.choice((0, 1)))}}
    for n in ("lv_cdn_diag_maf_dif_ch_int", "abs_def", "lv_ch", "lv_pl", "lv_cam_err", "lv_lam_fd2c"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.8:
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little")
                                                 & ~0x800)
        v[ram("abs_def")] = w(int.from_bytes(v[ram("abs_def")], "little") & ~0x10)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~0x10)
        v[ram("lv_cam_err")] = w(int.from_bytes(v[ram("lv_cam_err")], "little") & ~0x80)
    if rng.random() < 0.25:
        # open, not in power-up cut, the speed difference on minus the
        # window by vehicle speed (its table, 98876H, set to one value)
        r = rng.randint(1, 1000)
        v["cal"][0x98876] = w(r) * 6
        v["cal"].update({cal("lc_dt_cs_use"): b(0), cal("lc_clu_swi_hw"): b(0), cal("c_vs_min_dt"): b(0),
                         cal("c_pv_av_dt_open_min"): b(0xFF), cal("c_pv_av_dt_open_2_min"): b(0),
                         cal("c_n_dif_ref_lpf_aj_grd_min"): w(-0x8000)})
        for n, clr in (("lv_cdn_diag_maf_dif_ch_int", 0x800), ("abs_def", 0x10), ("lv_ch", 0x40), ("lv_pl", 4)):
            v[ram(n)] = w(int.from_bytes(v[ram(n)], "little") & ~clr)
        v[ram("pv_av")] = b(rng.randint(1, 255))
        v[ram("n_dif_ref_lpf_aj")] = w(-r + rng.randint(-1, 1))
    return v


TESTS = [Case("DriveTrain_Engaged", inputs, returns=(), runs=8000),
         Case("GearRatio_Detect", inputs, returns=(), runs=8000),
         Case("Init_GearRatio", inputs, returns=(), runs=100)]
