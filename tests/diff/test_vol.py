"""asw/vol.c against the assembly it replaced (vol.a66).

The temperatures near the calibrated standards (so the sum crosses 0),
the throttle gradient near its limits, the filter states 0 or random,
the flag words random (sparse at times); the maps are the image's. The
callees run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "6b031b8"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 0x400),
                       -rng.randrange(0, 0x400) & 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {}
    for n in ("tia", "tco", "n_32", "lsh_up_bank_1_v_efc_lsh_up"):
        v[ram(n)] = bytes([rng.choice((0, 0x28, 0x40, 0x60, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("tps_grd_sam", "eff_vol_cor_mmv", "maf_word", "n_C93C", "vo", "amp_ad", "amp", "amp_mdl",
              "maf_thr"):
        v[ram(n)] = w(rng)
    if rng.random() < 0.3:
        v[ram("eff_vol_cor_mmv")] = (0).to_bytes(2, "little")
    for n in ("lv_err_tps_det", "lv_cam_err", "lv_cat_diag_inh_1", "lv_err_maf_tps_ratio_2",
              "lv_cp_set_close", "lv_amp_ad_rst"):
        x = rng.getrandbits(16)
        if rng.random() < 0.5:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    c = {}
    for n in ("c_tco_stnd", "c_tcyl_stnd", "c_tia_stnd", "c_v_lsh_up_ls_ready", "lc_amp_inp_ena"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x40, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("c_tps_grd_ctl_stop_max", "c_tps_grd_ctl_stop_min"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("SetBits_lv_cp_set_close_508", 20), ("Set_lv_cp_set_close_d050", 200),
          ("Set_lv_cp_set_close_d052", 200), ("Reset_eff_vol_slop_540", 50), ("Calc_Prs_Up_Thr", 5000))]
