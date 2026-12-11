"""asw/ivvt/ivvt_short.c against the assembly it replaced (ivvt_short.a66).

Set_IVVT_Trip_Avl returns lv_diag_trip_avl_ivvt bit 10 in USR0. In
Diag_IVVT_ShortTrip the flag words are random (often sparse), state_ivvt
and the trip state are mostly 2 and 0/5, the speed, the oil temperature
and the counter sit near the calibrated limits (random calibration too),
and the bytes behind bit 8 are mostly zero. The maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "890d876"     # last commit with the assembly version

FLAGS = ("lv_diag_trip_avl_ivvt", "lv_can_bus_off_err", "lv_dur_igc_0_err", "lv_cam_ad_di_ivvt")
CAL = ("c_cam_hys_ad_ivvt", "c_cam_ini_in", "c_ctr_max_cam_sp_chg", "c_n_max_trip_ivvt",
       "c_n_min_trip_ivvt", "c_toil_max_diag_cam_dif_ivvt", "c_toil_max_trip_ivvt",
       "c_toil_min_diag_cam_dif_ivvt", "c_toil_min_trip_ivvt", "lc_diag_trip_ext_req_st_ivvt")
BYTES = ("toil", "n_32", "ctr_cam_sp_chg", "ivvt_in_struct_sp_ivvt_cam_sp_ivvt")
ZERO_MOSTLY = ("diag_c340", "crank_tim_0", "dtc_abc_slv_ivvt", "dtc_abc_ad_mec_ref_ivvt", "dtc_abc_cam_dif_ivvt",
               "ivvt_in_1_struct_diag_mec_ivvt_lv_end_psn_act_diag_ivvt",
               "ivvt_in_1_struct_hpwm_de_ad_ivvt_lv_adh_end_ivvt")


def b(rng):
    return rng.choice((0, 1, 2, 0x30, 0x50, 0x80, 0xA0, 0xFE, 0xFF, rng.getrandbits(8)))


def flags(rng):
    v = {}
    for n in FLAGS:
        w = rng.getrandbits(16)
        for _ in range(rng.randrange(3)):
            w &= rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    return v


def avl(rng):
    v = flags(rng)
    v["R12"] = rng.choice((0, 0x100, 0x10, 0x1F0, 1, 0x0F, rng.getrandbits(16)))
    return v


def diag(rng):
    v = flags(rng)
    for n in BYTES:
        v[ram(n)] = bytes([b(rng)])
    for n in ZERO_MOSTLY:
        v[ram(n)] = bytes([0 if rng.random() < 0.8 else rng.getrandbits(8)])
    v[ram("state_ivvt")] = rng.choice((2, 2, 2, 0, 0x102, rng.getrandbits(16))).to_bytes(2, "little")
    v[ram("ivvt_in_1_struct_diag_mec_ivvt_state_trip_ivvt")] = rng.choice(
        (0, 5, 0, 5, 1, 0x100, 0x105, rng.getrandbits(16))).to_bytes(2, "little")
    c = {}
    for n in CAL:
        if rng.random() < 0.5:
            c[cal(n)] = bytes([b(rng)])
    if c:
        v["cal"] = c
    return v


TESTS = [
    Case("Set_IVVT_Trip_Avl", avl, returns=("USR0",), runs=500),
    Case("Diag_IVVT_ShortTrip", diag, returns=(), runs=8000),
]
