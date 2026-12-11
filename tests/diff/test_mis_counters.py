"""asw/mis/mis_counters.c against the assembly it replaced (mis_counters.a66).

The TDC counters one below their windows' ends (400, 2000) in most runs,
the per-cylinder counts (0CA7AH, 0CA84H) and their sums around the
calibrated thresholds (set here; the count inside the FTP window around its
minimum), the misfire's segment 0-3; the error
flags, the inhibitions, the counters and the DTC states random; the fault
list's count 0-5. The DTC and status routines run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b2563f9"     # last commit with the assembly version

WORDS = ("lv_cdn_diag_maf_dif_ch_int", "lv_act_diagcps", "lv_carb_err", "lv_er_carb_b4", "lv_conf_mis", "obd_sf",
         "lv_cam_err", "lv_dur_igc_0_err", "lv_cps_err", "lv_ecu_stat", "lv_diag_trip_avl_ivvt", "lv_ecu_err",
         "dtc_ncpl_4_", "mis_nr_tdc_er", "mis_nr_tdc_er_hi", "mis_crank_seg", "mis_nr_a_inside_ftp")
BYTES = ("er_igc_dur_iv_sum", "mis_maf_in_byte_1_", "n_32", "maf_word_byte_1_", "ctr_mis_a", "ctr_mis_b", "mis_a_obd_ctr",
         "mis_b4_obd_ctr", "ctr_mis_b_startup", "inh_iv_mis", "inh_iv_as", "msk_cyl_igc_off", "imob_inj_cut",
         "mis_nr_off_iv", "mis_nr_puc", "dtc_st_inj_cyl0", "dtc_st_inj_cyl1", "dtc_st_inj_cyl2", "dtc_st_inj_cyl3",
         "dtc_st_mis_cyl0", "dtc_st_mis_cyl1", "dtc_st_mis_cyl2", "dtc_st_mis_cyl3", "dtc_done_t_seg", "dtc_done_mis",
         "mis_a_win_n_32_unt", "mis_a_win_n_32_ob", "mis_b_win_n_32_unt", "mis_b_win_n_32_ob")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    a = [rng.choice((0, rng.randint(0, 50), rng.getrandbits(16))) for _ in range(4)]
    bb = [rng.choice((0, rng.randint(0, 50), rng.getrandbits(16))) for _ in range(4)]
    sb = rng.getrandbits(10)
    v = {0xCA7A: b"".join(w(x) for x in a), 0xCA84: b"".join(w(x) for x in bb),
         ram("seg_nr_er"): b(rng.randint(0, 3)),
         ram("mis_nr_tdc_a"): w(rng.choice((0x18F, 0x18F, 0x18E, rng.getrandbits(16)))),
         ram("mis_nr_tdc_b"): w(rng.choice((0x7CF, 0x7CF, 0x7CE, rng.getrandbits(16)))),
         ram("mis_sum_b"): w(sb), ram("mis_sum_a"): w(rng.getrandbits(16)),
         ram("dtc_test_result"): b(rng.choice((0, 1, 2, 8))),
         ram("fmy_f_anz"): b(rng.randint(0, 5)), ram("fmy_s_f_anz"): b(rng.randint(0, 5)),
         "cal": {cal("c_mis_a_thd"): w(rng.choice((sum(a) & 0xFFFF, rng.getrandbits(16), rng.randint(0, 100)))),
                 cal("c_mis_a_min_nr"): w(rng.randint(0, 60)), cal("c_mis_b_min_nr"): w(rng.randint(0, 60)),
                 cal("c_mis_b1_thd"): w(sb + rng.randint(-2, 2)), cal("c_mis_b1_thd_at"): w(sb + rng.randint(-2, 2)),
                 cal("c_mis_b4_thd"): w(sb + rng.randint(-2, 2)), cal("c_mis_b4_thd_at"): w(sb + rng.randint(-2, 2)),
                 cal("c_mis_max_nr_off_iv"): b(rng.choice((0, 1, 2, 4))),
                 cal("c_mis_nr_a_min_ftp"): w(rng.getrandbits(8)),
                 cal("c_n_mis_ftp_max"): b(rng.getrandbits(8)), cal("c_maf_mis_ftp_max"): b(rng.getrandbits(8))}}
    for n in WORDS:
        v[ram(n)] = w(rng.getrandbits(16))
    for n in BYTES:
        v[ram(n)] = b(rng.getrandbits(8))
    for n in ("ctr_mis_a", "ctr_mis_b"):
        v[ram(n)] = b(rng.choice((0xFF, 0xFE, rng.getrandbits(8))))
    for n in ("mis_a_obd_ctr", "mis_b4_obd_ctr", "ctr_mis_b_startup", "mis_nr_off_iv", "mis_nr_puc"):
        v[ram(n)] = b(rng.choice((0, 1, 2, 3, 4, 5)))
    v[ram("er_igc_dur_iv_sum")] = b(rng.choice((0x31, 0x32, rng.getrandbits(8))))
    ftp = rng.getrandbits(8)
    v[ram("mis_nr_a_inside_ftp")] = w(ftp)
    v["cal"][cal("c_mis_nr_a_min_ftp")] = w(rng.choice((ftp, ftp + 1, ftp + 2, rng.getrandbits(8))))
    if rng.random() < 0.7:
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(rng.getrandbits(16) & ~0x800)
        v[ram("lv_act_diagcps")] = w(rng.getrandbits(16) & ~0x8000)
    return v


TESTS = [Case("Calc_Mis_Rate_Err", inputs, returns=(), runs=8000),
         Case("Init_Misfire_Counters", inputs, returns=(), runs=1000),
         Case("Calc_Mis_Inh_IV", inputs, returns=(), runs=500),
         Case("Diag_DTC_T_Seg", inputs, returns=(), runs=1000),
         Case("Diag_DTC_Mis", inputs, returns=(), runs=1000)]
