"""asw/tps/tps_vs.c against the assembly it replaced (tps_vs.a66).

The throttle input around the range and hysteresis limits (set in
calibration), its noise counters and timers around theirs. The speed's
measuring structures (0CDE0H, 0CDECH) point their write and read index
bytes and their capture rings (16 periods of 32 bits) into RAM at
0E100H/0E180H; the state 0, 1, 2 or random, the indexes equal or not,
the periods small or large (the divisor's normalisation, a high word up
to FFFFh). The source configuration 0-4, the calibrated minimum and
factor large enough for a 32-bit product; the plausibility conditions
met in half the runs. The DTC routines run as they are; the SFR resets
aren't compared. NVM_Save_s641's recorded source address
(bl_exec_src_ptr) and the sum it points at are compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "cee4d1f"     # last commit with the assembly version

MEAS = (0xCDE0, 0xCDEC)
AREA = (0xE100, 0xE180)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def meas(rng, v, m, a):
    wr, rd = rng.randint(0, 15), rng.randint(0, 15)
    if rng.random() < 0.3:
        rd = wr
    per = rng.choice((rng.getrandbits(16), rng.getrandbits(20), rng.getrandbits(24), rng.getrandbits(32)))
    ring = b"".join((max(0, per + rng.randint(-50, 50)) & 0xFFFFFFFF).to_bytes(4, "little") for _ in range(16))
    v[m] = b(rng.choice((0, 1, 2, 2, rng.getrandbits(8)))) + b(rng.getrandbits(8)) + \
        w(rng.choice((0, 1, 2, rng.getrandbits(16)))) + w(rng.getrandbits(16)) + w(a) + w(a + 1) + w(a + 0x10)
    v[a] = b(wr) + b(rd)
    v[a + 0x10] = ring


def inputs(rng):
    raw = rng.getrandbits(10)
    tmin, tmax = rng.randint(0, 80), rng.randint(150, 255)
    v = {ram("adc_tps"): w(rng.getrandbits(6) << 10 | raw),
         ram("tps_mes_10_diag"): w(raw + rng.randint(-20, 20)), ram("tps_mes_diag"): b((raw >> 2) + rng.randint(-5, 5)),
         ram("lv_err_tps_det"): w(rng.getrandbits(16)), ram("sched_flags2"): w(rng.getrandbits(16)),
         ram("lv_cam_err"): w(rng.getrandbits(16) & ~(0x1AF if rng.random() < 0.6 else 0)),
         ram("dtc_test_result"): b(rng.choice((0, 1, 2, 8))), ram("tps_mes_prev"): b(rng.getrandbits(8)),
         ram("t_tps_noise_1"): b(rng.choice((0, 1, 2, 0xFE, 0xFF, rng.getrandbits(8)))),
         ram("ctr_tps_noise"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("t_tps_noise_2"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         ram("t_tps_noise_3"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         ram("dtc_abc_tps_mes"): b(rng.choice((0, 1))), ram("lv_amp_ad_rst"): w(rng.getrandbits(16)),
         ram("lv_err_maf_tps_ratio_2"): w(rng.getrandbits(16)), ram("n_32"): b(rng.getrandbits(8)),
         ram("conf_vs"): b(rng.choice((0, 1, 2, 3, 3, 4))), ram("vs"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("p_vs_meas"): w(rng.choice(MEAS)), ram("vs_cap_ctr0"): b(rng.getrandbits(8)),
         ram("vs_cap_ctr1"): b(rng.getrandbits(8)), ram("t_vs_min_learn"): w(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("vs_scale"): w(rng.getrandbits(16)), ram("vs_fac_div"): w(rng.choice((1, 4, rng.getrandbits(16) | 1))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000), ram("lv_ct"): w(rng.getrandbits(16)),
         ram("lv_iga_tra_knk"): w(rng.getrandbits(16)), ram("lv_conf_mis"): w(rng.getrandbits(16)),
         ram("tco"): b(rng.getrandbits(8)), ram("n_max_thd"): w(rng.getrandbits(16)),
         ram("n_C93C"): w(rng.getrandbits(16)), ram("maf_word_byte_1_"): b(rng.getrandbits(8)),
         ram("t_vs_min_diag"): w(rng.choice((0, 1, 5, 6, rng.getrandbits(16)))),
         ram("lv_cdn_diag_vs_plaus"): w(rng.getrandbits(16)),
         "cal": {cal("c_tps_mes_min_diag"): b(tmin), cal("c_tps_mes_max_diag"): b(tmax),
                 cal("c_tps_hys"): w(rng.randint(0, 30)), cal("c_tps_grd_max"): b(rng.getrandbits(4)),
                 cal("c_tps_mes_pos_dif"): b(rng.getrandbits(4)), cal("c_tps_mes_neg_dif"): b(rng.getrandbits(4)),
                 cal("c_t_tps_noise_1"): b(rng.choice((0, 1, 3))), cal("c_ctr_max_tps_noise"): b(rng.choice((0, 1, 3))),
                 cal("c_n_max_tps_noise"): b(rng.getrandbits(8)),
                 cal("c_conf_vs"): b(rng.choice((0, 1, 2))), cal("c_vs_min_0"): b(rng.getrandbits(8)),
                 cal("c_vs_min_1_2"): b(rng.getrandbits(8)), cal("c_vs_fac_0"): w(rng.getrandbits(16) | 1),
                 cal("c_vs_fac_1_2"): w(rng.getrandbits(16) | 4),
                 cal("c_vs_min_learn"): b(rng.getrandbits(6)), cal("c_vs_dif_max_learn"): b(rng.getrandbits(6)),
                 cal("c_t_vs_min_diag"): w(rng.choice((5, rng.getrandbits(4)))),
                 cal("c_t_vs_min_diag_at"): w(rng.choice((6, rng.getrandbits(4))))}}
    if rng.random() < 0.5:
        # the plausibility conditions met (speed 0 with engine load)
        v.update({ram("lv_ecu_stat"): w(0x0A00), ram("lv_ct"): w(0), ram("lv_iga_tra_knk"): w(0), ram("tco"): b(0xFF),
                  ram("n_max_thd"): w(0xFFFF), ram("n_C93C"): w(0), ram("maf_word_byte_1_"): b(0xFF), ram("n_32"): b(0xFF)})
        v["cal"].update({cal("c_tco_vs_min_diag"): b(0), cal("c_n_vs_max_hys_diag"): w(0)})
    for m, a in zip(MEAS, AREA):
        meas(rng, v, m, a)
    return v


def acq(rng):
    v = inputs(rng)
    v["R12"] = rng.choice(MEAS)
    return v


W = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)
TESTS = [Case("Acq_TPS_Mes_Mon", inputs, returns=(), runs=6000),
         Case("Calc_VS", inputs, returns=(), runs=2000),
         Case("Calc_VS_ConfLearn", inputs, returns=(), runs=8000),
         Case("Acq_VehicleSpeed", acq, returns=("RL4",), near=True, runs=4000),
         Case("Set_t_vs_min_diag_788", inputs, returns=(), runs=50),
         Case("NVM_Save_s641", lambda rng: {ram("nvm_blk_off"): w(0x2000), ram("nvm_blk_pag"): w(3)},
              returns=(), runs=50, watch=W)]
