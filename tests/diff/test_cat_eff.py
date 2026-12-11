"""asw/cat/cat_eff.c against the assembly it replaced (cat_eff.a66).

p_lam_bank1 points to a structure in RAM (0CE00H). The step counter +131H
on each value (0, 1, 2-3, 4+, FFh); the rear signal, the window's sums and
means around each other and the calibrated window (set in calibration);
lambda, speed and air mass near their averages and the dynamics limits;
the alternation bit, OBD and the flags random, the gates open in half the
runs (the conditions' maps held wide). The DTC and the frequency-check
routines run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5ebe0fd"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flag(v, n, set_=0, clr=0):
    v[ram(n)] = w((int.from_bytes(v[ram(n)], "little") | set_) & ~clr)


def inputs(rng):
    mvmin, mvmax = rng.randint(0, 300), rng.randint(500, 900)
    mv = rng.randint(mvmin - 5, mvmax + 5)
    near = lambda x, d=3: (x + rng.randint(-d, d)) & 0xFFFF  # noqa: E731
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x131: b(rng.choice((0, 1, 2, 3, 4, 5, 0xFF, rng.getrandbits(8)))),
         BANK + 0x96: w(near(mv, 50)), BANK + 0x0E: w(rng.getrandbits(16)), BANK + 0x128: w(rng.getrandbits(16)),
         BANK + 0x12A: w(rng.choice((0, rng.getrandbits(10), rng.getrandbits(16)))),
         BANK + 0x12C: b(rng.getrandbits(4)), BANK + 0x12E: w(rng.getrandbits(rng.choice((8, 16)))),
         BANK + 0x132: w(rng.getrandbits(16)), BANK + 0x134: w(rng.choice((0, near(mv), mv))),
         BANK + 0x136: w(rng.getrandbits(10)), BANK + 0x138: w(rng.getrandbits(16)),
         BANK + 0x13A: w(rng.choice((0, rng.randint(-300, 300)))),
         BANK + 0x13E: w(rng.choice((0, 1, rng.getrandbits(6)))),
         BANK + 0x142: w(rng.choice((0, 1, rng.getrandbits(8)))), BANK + 0x144: w(rng.getrandbits(16)),
         BANK + 0x106: w(rng.choice((4, 4, rng.getrandbits(16)))),
         ram("n_C93C"): w(rng.getrandbits(16)), ram("n_mmv_cat"): w(rng.getrandbits(16)),
         ram("maf_word"): w(rng.getrandbits(16)), ram("maf_mmv_cat"): w(rng.getrandbits(16)),
         ram("maf_kgh"): w(rng.getrandbits(16)), ram("tps_grd_abs"): b(rng.getrandbits(8)),
         ram("vs"): b(rng.getrandbits(8)), ram("n_32"): b(rng.getrandbits(8)), ram("tco"): b(rng.getrandbits(8)),
         ram("lv_cat_diag_cond"): b(rng.getrandbits(8)), ram("cl_mmv"): w(rng.getrandbits(16)),
         ram("cp_state"): w(rng.choice((5, rng.getrandbits(16)))), ram("maf_word_byte_1_"): b(rng.getrandbits(8)),
         ram("conf_cat_eff"): b(rng.choice((1, 1, 0))),
         "cal": {cal("c_vls_cat_mv_min"): w(mvmin), cal("c_vls_cat_mv_max"): w(mvmax),
                 cal("c_vls_cat_mv_delta_max"): w(rng.getrandbits(10)),
                 cal("c_vls_cat_mv_dif_max"): w(rng.getrandbits(8)),
                 cal("c_sum_min_cat_diag"): w(rng.getrandbits(6)), cal("c_cat_max_diag"): b(rng.getrandbits(8)),
                 cal("c_lam_mv_dyw_cat"): w(rng.getrandbits(16)), cal("c_n_dyw_cat"): w(rng.getrandbits(16)),
                 cal("c_maf_dyw_cat"): w(rng.getrandbits(16)), cal("c_maf_int_min_cat"): w(rng.getrandbits(12)),
                 cal("c_tps_grd_sum_min"): w(rng.getrandbits(8)), cal("c_tps_grd_sum_max"): w(rng.getrandbits(9)),
                 cal("c_tps_grd_dec_sum"): b(rng.getrandbits(4)), cal("c_tps_grd_dec"): b(rng.getrandbits(8)),
                 cal("c_cl_mmv_max_cat_diag"): w(rng.getrandbits(16))}}
    for n in ("lv_inh_fsd_cp", "obd_sf", "state_cat_diag", "lv_cam_ad_di_ivvt", "state_lam_ctl", "state_lam_ctl2",
              "lv_fcut_fast", "lv_cp_act", "lv_cat_diag_inh_1", "lv_ecu_stat", "abs_def"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        flag(v, "obd_sf", 0x2000)
        flag(v, "state_lam_ctl", 1)
        flag(v, "state_cat_diag", 4, 0x2000)
        flag(v, "lv_fcut_fast", 0, 0x40)
        flag(v, "lv_cp_act", 0, 0x40)
        flag(v, "lv_cat_diag_inh_1", 0, 4)
        v[BANK + 0x106] = w(4)
        v[ram("vs")] = b(rng.randint(1, 254))
        v[ram("maf_word")] = w(rng.randint(1, 0xFFFE))
        v[ram("cp_state")] = w(0)
        v[ram("tco")] = b(0xFF)
        v["cal"].update({cal("c_vs_min_cat"): b(0), cal("c_vs_max_cat"): b(0xFF), cal("c_tco_min_cat"): b(0),
                         cal("c_temp_min_cat"): b(0), cal("c_temp_max_cat"): b(0xFF), cal("c_temp_hys_cat"): b(0)})
        v[ram("lv_cat_diag_cond")] = b(rng.randint(1, 254))
        # the air-mass window's maps (at 92E20H/92E2CH: 6 words after a
        # 6-byte axis) set to 0 and FFFFh
        v["cal"][0x92E2C] = w(0) * 6
        v["cal"][0x92E20] = w(0xFFFF) * 6
        r = rng.random()
        if r < 0.35:
            # a window to evaluate, its mean agreeing with the last one
            n = rng.randint(1, 20)
            m = rng.choice((mvmin, mvmin + 1, rng.randint(mvmin + 1, mvmax - 1)))
            flag(v, "lv_inh_fsd_cp", 2)
            flag(v, "state_cat_diag", 8)
            v[BANK + 0x131] = b(rng.choice((4, 5)))
            v[BANK + 0x13E] = w(n)
            v[BANK + 0x132] = w(m * n + rng.randint(0, n - 1))
            v[BANK + 0x134] = w(rng.choice((m, mvmin, mvmin + 1, mvmax - 1)))
            v[BANK + 0x142] = w(rng.choice((cs := rng.getrandbits(6), cs - 1, cs + 1)))
            v["cal"][cal("c_sum_min_cat_diag")] = w(cs)
            v["cal"][cal("c_vls_cat_mv_dif_max")] = w(0xFFFF)
        elif r < 0.6:
            # running, the catalyst temperature on its window's edges
            lo, hys = rng.randint(10, 100), rng.randint(0, 10)
            hi = rng.randint(150, 240)
            v["cal"].update({cal("c_temp_min_cat"): b(lo), cal("c_temp_max_cat"): b(hi),
                             cal("c_temp_hys_cat"): b(hys)})
            v[BANK + 0x131] = b(rng.choice((1, 2, 3)))
            v[ram("lv_cat_diag_cond")] = b(rng.choice((lo - hys, hi + hys)) + rng.randint(-1, 1))
    return v


TESTS = [Case("Diag_Cat_Eff_Main", inputs, returns=(), runs=8000),
         Case("Calc_Cat_MMV", inputs, returns=(), runs=4000),
         Case("Calc_Cat_Eff_Ratio", inputs, returns=(), runs=200)]
