"""asw/toil/toil_fca.c against the assembly it replaced (toil_fca.a66).

The gates (lv_ecu_stat bit 9, sched_flags2 bit 14) mostly open and the
fault flags (lv_can_bus_off_err, lv_cam_err, lv_lam_lim_1_err,
lv_err_pres_mwss) set a fifth of the time; the measured and modelled oil
temperatures, their spreads and the coolant drawn around the calibrated
limits (set in calibration), so every DTC sees both results. The DTC
records run as they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7423c9e"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, p):
    x = 0
    for n in range(16):
        if rng.random() < p:
            x |= 1 << n
    return w(x)


def inputs(rng):
    lim = {n: rng.getrandbits(8) for n in (
        "c_toil_max_diag", "c_toil_min_diag", "c_tco_max_toil_diag", "c_tco_min_toil_diag",
        "c_tco_st_max_toil_stuck_diag", "c_tco_th_open", "c_tco_st_min_toil_plaus_l",
        "c_toil_mdl_plaus_diag_l", "c_toil_min_diag_cam_dif_ivvt", "c_tco_min_toil_plaus_h",
        "c_toil_max_diag_cam_dif_ivvt", "c_toil_grd_max")}
    near = lambda n: b(lim[n] + rng.randint(-1, 1) if rng.random() < 0.6 else rng.getrandbits(8))  # noqa: E731
    p = rng.choice((0.0, 0.05, 0.2))
    gate = lambda bit: w(rng.getrandbits(16) | (1 << bit) if rng.random() < 0.85 else 0)  # noqa: E731
    v = {ram("lv_ecu_stat"): gate(9), ram("sched_flags2"): gate(14),
         ram("lv_can_bus_off_err"): flags(rng, p), ram("lv_cam_err"): flags(rng, p),
         ram("lv_lam_lim_1_err"): flags(rng, p), ram("lv_err_pres_mwss"): flags(rng, p * 2),
         ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, p), ram("lv_pl"): flags(rng, p),
         ram("toil_mes"): near(rng.choice(("c_toil_max_diag", "c_toil_min_diag",
                                           "c_toil_min_diag_cam_dif_ivvt", "c_toil_max_diag_cam_dif_ivvt"))),
         ram("toil_mdl_byte_3_"): near("c_toil_mdl_plaus_diag_l"),
         ram("tco"): near(rng.choice(("c_tco_max_toil_diag", "c_tco_min_toil_diag", "c_tco_min_toil_plaus_h"))),
         ram("tco_st"): near(rng.choice(("c_tco_st_max_toil_stuck_diag", "c_tco_st_min_toil_plaus_l"))),
         ram("tco_sub_byte_1_"): near("c_tco_th_open"), ram("tco_mes"): near("c_tco_th_open"),
         ram("t_ast"): w(rng.getrandbits(16)),
         ram("adc_toil"): w(rng.getrandbits(16)),
         "cal": {cal(n): b(x) for n, x in lim.items()}}
    for n in ("toil_mes_max_diag", "toil_mes_min_diag", "toil_mdl_max_diag", "toil_mdl_min_diag",
              "toil", "toil_mdl_max", "dtc_toil_sub"):
        v[ram(n)] = b(rng.choice((0, 0xFF, rng.getrandbits(8))))
    return v


TESTS = [Case("Acq_TOIL_2", inputs, returns=(), runs=3000),
         Case("Reset_toil_mes_max_diag_fca", inputs, returns=(), runs=200),
         Case("Diag_TOIL", inputs, returns=(), runs=10000),
         Case("Reset_state_rbm_toil_stuck_374", inputs, returns=(), runs=50)]
