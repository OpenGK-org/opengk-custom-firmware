"""asw/is/is_cat.c against the assembly it replaced (is_cat.a66).

The speed against c_n_max_idle_calc (mostly below); the gates (automatic,
drive, A/C, catalyst heating, IVVT limp-home, idle) and lv_maf_puls random;
the set point's words (bases, selection, additions, minimums, ramp, last
value) near each other, the ramp often on the target; the battery voltage
and its filter, the delays around their calibrated limits, the speed
difference's history and filter around -150 and 0; the coolant step
against its hysteresis. Calibration switches (lc_n_sp_is_cor_calc) 0 or 1.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3b575d2"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    sp = rng.randint(0x200, 0x1800)
    near = lambda d=40: (sp + rng.randint(-d, d)) & 0xFFFF if rng.random() < 0.8 else rng.getrandbits(16)  # noqa: E731
    nmax = rng.getrandbits(16)
    n = rng.choice((near(200), nmax, nmax + 1, rng.getrandbits(16)))
    t_on, t_off = rng.getrandbits(8), rng.getrandbits(8)
    vb_on, vb_off = rng.getrandbits(8), rng.getrandbits(8)
    tco, tco_prev = rng.getrandbits(8), rng.getrandbits(8)
    v = {ram("n_C93C"): w(n), ram("n_sp_is"): w(near()), ram("lv_n_sp_is_sel"): w(near()),
         0xCCC8: b"".join(w(near()) for _ in range(6)),
         ram("n_sp_is_add_ch0"): w(rng.getrandbits(9)), ram("n_sp_is_add_ch1"): w(rng.getrandbits(9)),
         ram("n_sp_is_add_conv"): w(rng.getrandbits(9)),
         ram("n_sp_is_add_vb"): w(near()), ram("n_sp_is_min_vs"): w(near()), ram("n_sp_is_add_cfa"): w(near()),
         ram("n_sp_is_prev"): w(near()), ram("n_sp_is_ramp"): w(rng.choice((near() * 4, sp * 4))),
         ram("n_sp_is_ramp_rate"): w(rng.getrandbits(8)), ram("n_sp_is_dif"): w(rng.getrandbits(16)),
         ram("t_hys_n_sp_dif"): w(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("tco"): b(tco), ram("tco_prev_idle"): b(rng.choice((tco, tco_prev))),
         ram("tco_st"): b(rng.getrandbits(8)), ram("vs"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("vb"): b(rng.choice((vb_on, vb_on - 1, vb_off, vb_off + 1, rng.getrandbits(8)))),
         ram("vb_filt_idle"): w(rng.getrandbits(16)),
         ram("t_dly_vb_on"): w(rng.choice((2 * t_on, 2 * t_on - 1, rng.getrandbits(9)))),
         ram("t_dly_vb_off"): w(rng.choice((2 * t_off, 2 * t_off - 1, rng.getrandbits(9)))),
         ram("state_cfa"): b(rng.choice((3, 3, rng.getrandbits(8)))),
         ram("lv_lam_f756"): w(rng.getrandbits(8)), ram("n_sp_is_adj_asa"): b(rng.getrandbits(8)),
         ram("amp"): w(rng.getrandbits(16)), ram("t_ast"): w(rng.getrandbits(16)),
         ram("n_sp_is_cor_add_mmv"): w(rng.getrandbits(10)), ram("n_sp_is_cor_2"): w(near()),
         ram("n_dif_3"): w(rng.choice((sp - n, rng.getrandbits(16)))), ram("n_dif_1"): w(rng.getrandbits(16)),
         ram("n_dif_2"): w(rng.getrandbits(16)), ram("n_dif_mmv"): w(rng.choice((0, -150, rng.getrandbits(16)))),
         ram("n_max_tol_st"): b(rng.getrandbits(8)),
         "cal": {cal("c_n_max_idle_calc"): w(nmax),
                 cal("c_t_n_min_add_on"): b(t_on), cal("c_t_n_min_add_off"): b(t_off),
                 cal("c_vb_n_min_add_on"): b(vb_on), cal("c_vb_n_min_add_off"): b(vb_off),
                 cal("c_vs_min_crp"): b(rng.getrandbits(8)), cal("c_dri_vs_min_vb"): b(rng.getrandbits(8)),
                 cal("c_tco_hys_n_sp_is_dif"): b(rng.choice(((tco - tco_prev) & 0xFF, rng.getrandbits(8)))),
                 cal("c_t_hys_n_sp_is_dif"): w(rng.getrandbits(8)),
                 cal("lc_n_sp_is_cor_calc"): b(rng.choice((0, 1))),
                 cal("c_fac_n_sp_is_cor"): b(rng.getrandbits(8)),
                 cal("c_n_sp_is_add_lpf_thd"): w(rng.getrandbits(9)),
                 cal("c_n_sp_is_add_act_min"): w(rng.getrandbits(9)),
                 cal("c_n_dif_min_mmv"): w(-rng.getrandbits(9)),
                 cal("c_n_dif_crlc"): b(rng.getrandbits(8)), cal("c_n_dif_fac"): b(rng.getrandbits(8))}}
    if rng.random() < 0.8:
        v["cal"][cal("c_n_max_idle_calc")] = w(0xFFFF)
    for nm in ("abs_def", "lv_act_aj", "lv_im_acin", "lv_ch", "lv_maf_puls", "lv_diag_trip_avl_ivvt", "lv_cam_err",
               "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_ct"):
        v[ram(nm)] = w(rng.getrandbits(16))
    r = rng.random()
    if r < 0.25:
        # the speed difference on -150 with the filter running
        nsp = rng.randint(0x200, 0x1800)
        v[ram("n_sp_is")] = w(nsp)
        v[ram("n_C93C")] = w(nsp + 150 + rng.randint(-1, 1))
        v[ram("n_dif_3")] = w(-rng.randint(151, 400))
        v["cal"][cal("c_n_max_idle_calc")] = w(0xFFFF)
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little")
                                                 | 0x4000)
        v[ram("lv_maf_puls")] = w((int.from_bytes(v[ram("lv_maf_puls")], "little") | 8) & ~0x10)
    elif r < 0.5:
        # the speed on the set point plus c_n_sp_is_add_lpf_thd (factor 80H:
        # n_sp_is_cor_2 is the speed)
        nsp, thd = rng.randint(0x200, 0x1800), rng.getrandbits(9)
        v[ram("n_sp_is")] = w(nsp)
        v[ram("n_C93C")] = w(nsp + thd + rng.randint(-1, 1))
        v["cal"].update({cal("c_n_max_idle_calc"): w(0xFFFF), cal("c_fac_n_sp_is_cor"): b(0x80),
                         cal("c_n_sp_is_add_lpf_thd"): w(thd), cal("lc_n_sp_is_cor_calc"): b(1)})
        v[ram("lv_ct")] = w(int.from_bytes(v[ram("lv_ct")], "little") | 1)
    return v


TESTS = [Case("Calc_N_SP_IS_Sel", inputs, returns=(), runs=8000),
         Case("Calc_N_SP_IS_Base", inputs, returns=(), runs=2000),
         Case("Calc_N_SP_Add_Cat", inputs, returns=(), runs=500),
         Case("Tail_Calc_N_SP_Add_Cat_b92", inputs, returns=(), runs=100),
         Case("Calc_N_SP_IS_Cor", inputs, returns=(), runs=4000),
         Case("Calc_N_DIF", inputs, returns=(), runs=4000),
         Case("Init_N_SP_IS", inputs, returns=(), runs=300)]
