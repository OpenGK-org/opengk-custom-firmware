"""asw/ivvt/ivvt_transition.c against the assembly it replaced
(ivvt_transition.a66).

state_ivvt is 0-4 or another word, state_ivvt_tran often 5 or 0CH; the
temperatures, the voltage and the counters sit near the calibrated
limits (random calibration too); the flag words are random. The maps are
the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

FLAGS = ("lv_ct", "lv_dc_rbm", "lv_cp_set_close", "lv_err_tps_det",
         "lv_diag_trip_avl_ivvt", "lv_cam_ad_di_ivvt")
CAL = ("c_cam_inh_ivvt", "c_dly_is_ad", "c_sum_cyc_cam_diag_ivvt", "c_tco_ad_max_is",
       "c_tco_ad_min_is", "c_toil_hys_ivvt", "c_toil_min_ivvt", "c_vb_max_ivvt", "c_vb_min_ivvt")


def inputs(rng):
    v = {}
    for n in FLAGS:
        w = rng.getrandbits(16)
        if rng.random() < 0.5:
            w &= rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    v[ram("state_ivvt")] = rng.choice((0, 1, 2, 4, 0, 1, 2, 4, 3, 0x100, rng.getrandbits(16))).to_bytes(2, "little")
    v[ram("state_ivvt_tran")] = rng.choice((5, 0x0C, 0, rng.getrandbits(16))).to_bytes(2, "little")
    v[ram("n_dif")] = rng.choice((0, 1, 0x8000, 0xFFFF, rng.randrange(0, 200),
                                  -rng.randrange(0, 200) & 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for n in ("ctr_dly_is_ad", "tco", "ctr_cyc_cam_diag_ivvt", "toil", "vb", "n_32"):
        v[ram(n)] = bytes([rng.choice((0, 1, 0x30, 0x50, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))])
    c = {}
    for n in CAL:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1, 2, 0x30, 0x50, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))])
    if rng.random() < 0.4:
        c[cal("c_n_delta")] = rng.choice((0, 50, 0x8000, 0xFFFF)).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("IdleSpeedAdapt_Cond", 3000), ("IVVT_Set_Inhibit", 200), ("Start_Tmr_IVVT_Toil", 300),
          ("Reset_state_ivvt", 50), ("IVVT_State_Transition", 8000), ("Set_IVVT_Released", 20))]
