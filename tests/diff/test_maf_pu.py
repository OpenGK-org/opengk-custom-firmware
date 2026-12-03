"""asw/maf/maf_pu.c against the assembly it replaced (maf_pu.a66).

lv_pl's state bits (0-4) and lv_cdn_diag_maf_dif_ch_int bit 14 on each
state of the machine (or random); the speeds, the idle speed limit, the
gradient, the power-up timers, the start counter and the temperatures
around each other and their calibrated limits (set in calibration),
including exactly on them; the error and configuration flags random. The
routines called on the way (the start's end calls about 45) run as they
are on random RAM, with idx_cp_prs_ring 0-15 and fmy_f_anz 0-5 as the
firmware keeps them (see test_sw_pump_2).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3de4bda"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    n32, nmax, tmin, tpu = rng.getrandbits(8), rng.getrandbits(16), rng.getrandbits(16), rng.getrandbits(16)
    near = lambda x, d=2: (x + rng.randint(-d, d)) if rng.random() < 0.7 else rng.getrandbits(16)  # noqa: E731
    cb = {n: rng.choice((n32, n32 + 1, rng.getrandbits(8)))
          for n in ("c_n_max_bol_st", "c_n_max_inf", "c_n_min_lgrd_pu", "c_n_min_puc_diag")}
    grd = rng.getrandbits(8)
    v = {ram("n_32"): b(n32), ram("n_C93C"): w(near(nmax, 1)), ram("n_sp_is_max"): w(nmax),
         ram("n_grd"): b(grd), ram("n_hys_pu"): b(rng.getrandbits(6)),
         ram("n_min_pl_cond"): b(rng.choice((n32, n32 + 1, n32 - 1, rng.getrandbits(8)))),
         ram("t_pu"): w(tpu), ram("t_min_pu"): w(rng.choice((tpu, tpu - 1, tpu + 1, tmin, rng.getrandbits(16)))),
         ram("ctr_bol_st"): w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(8), rng.getrandbits(16)))),
         ram("t_is"): w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16)))),
         ram("vs"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("tco"): b(rng.getrandbits(8)), ram("tia"): b(rng.getrandbits(8)),
         ram("tar_gc"): b(rng.getrandbits(8)), ram("gr_mt"): b(rng.getrandbits(8)),
         ram("maf_mmv"): w(rng.getrandbits(16)), ram("maf_word"): w(rng.getrandbits(16)),
         ram("idx_cp_prs_ring"): b(rng.randrange(16)), ram("fmy_f_anz"): b(rng.randrange(6)),
         ram("lam_bank_1_lam_up_lam_up_carrier"): w(rng.getrandbits(16)),
         "cal": {**{cal(n): b(x) for n, x in cb.items()},
                 cal("c_n_grd_min"): b(rng.choice((grd, grd + 1, grd - 1, rng.getrandbits(8)))),
                 cal("c_n_grd_min_pu"): b(rng.choice((grd, grd + 1, grd - 1, rng.getrandbits(8)))),
                 cal("c_t_max_pu"): w(rng.choice((tpu, tpu - 1, rng.getrandbits(16)))),
                 cal("c_tco_min_pu"): b(rng.getrandbits(8)), cal("c_tco_min_puc_st"): b(rng.getrandbits(8)),
                 cal("c_maf_mmv_dif_min_pu"): b(rng.getrandbits(8))}}
    for n in ("lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_ct", "lv_conf_mis", "state_out_fault", "lv_err_tps_det",
              "lv_asr_act", "lv_n_max_isa_err", "obd_sf", "abs_def", "lv_ch", "lv_ast", "lv_maf_trim",
              "lv_dur_igc_0_err", "lv_cam_err"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.85:
        st = rng.choice((1, 2, 4, 0, 0x10, 0))
        pl = int.from_bytes(v[ram("lv_pl")], "little")
        v[ram("lv_pl")] = w((pl & ~0x17) | st)
        cdn = int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little") & ~0x4000
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(cdn | (0x4000 if st == 0 and rng.random() < 0.7 else 0))
    if rng.random() < 0.5:
        v[ram("lv_dur_igc_0_err")] = w(int.from_bytes(v[ram("lv_dur_igc_0_err")], "little") & ~0x6000)
        v[ram("lv_cam_err")] = w(int.from_bytes(v[ram("lv_cam_err")], "little") & ~3)
    if rng.random() < 0.25:
        # part load to power up past every gate before the gradient test
        # (lv_pl bit 6 by n_grd against c_n_grd_min_pu, on and next to it)
        v[ram("lv_pl")] = w((int.from_bytes(v[ram("lv_pl")], "little") & ~0x1F) | 1)
        v[ram("lv_ct")] = w(int.from_bytes(v[ram("lv_ct")], "little") | 1)
        v[ram("n_C93C")] = w(nmax)
        v[ram("lv_err_tps_det")] = w(int.from_bytes(v[ram("lv_err_tps_det")], "little") | 0x80)
        v[ram("tco")] = b(rng.randint(1, 255))
        v[ram("n_32")] = b(rng.randint(0, 254))
        v[ram("maf_mmv")] = w(0xFF00 | rng.getrandbits(8))
        v[ram("maf_word")] = w(rng.getrandbits(8))
        v["cal"].update({cal("c_tco_min_pu"): b(0), cal("c_maf_mmv_dif_min_pu"): b(0),
                         cal("c_n_min_lgrd_pu"): b(0xFF), cal("c_n_max_bol_st"): b(0),
                         cal("c_n_grd_min_pu"): b(grd - rng.choice((0, 1)))})
    return v


TESTS = [Case("Calc_MAF_Dif_CH_Cond", inputs, returns=(), runs=8000),
         Case("EngState_TrailThrottle", inputs, returns=(), runs=500),
         Case("Calc_t_pu", inputs, returns=(), runs=1000),
         Case("Calc_PL_State_FromVS", inputs, returns=(), runs=1000),
         Case("Calc_t_min_pu", inputs, returns=(), runs=1000)]
