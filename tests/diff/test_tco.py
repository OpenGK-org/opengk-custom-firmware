"""asw/tco.c against the assembly it replaced (tco.a66).

The flag words random (sparse at times, so the fault bits are often
clear), the coolant temperatures near each other, the timer and the
in-use counters small or random; the maps are the image's. The DTC
record runs on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "9fc51f6"     # last commit with the assembly version


def b(rng):
    return rng.choice((0, 1, 0x40, 0x60, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    v = {ram("t_tco_min"): rng.choice((0, 1, 2, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("t_ast"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("ctr_comp_rbm_tco_plaus"): rng.choice((0, 1, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("ctr_cdn_rbm_tco_plaus"): rng.choice((0, 1, 8, rng.getrandbits(16))).to_bytes(2, "little")}
    for n in ("tco", "tco_st", "tia_st", "tco_sub_byte_1_", "state_rbm_tco_plaus", "conf_cat_eff"):
        v[ram(n)] = bytes([b(rng)])
    for n in ("obd_sf", "lv_cam_err", "lv_lam_lim_1_err", "lv_inh_fsd_cp", "sched_flags2",
              "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "dtc_grp_lam"):
        x = rng.getrandbits(16)
        if n in ("lv_cam_err", "lv_lam_lim_1_err") and rng.random() < 0.6:
            x &= rng.getrandbits(16) & rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_lv_inh_fsd_cp_b87e", 200), ("Set_lv_inh_fsd_cp_b87f", 200), ("ClrBits_lv_inh_fsd_cp_7f8", 50),
          ("Calc_FSD_Precond", 2000), ("Reset_state_rbm_tco_plaus_86a", 50),
          ("ClrBits_state_rbm_tco_plaus_874", 50), ("Calc_FSD_Precond_2", 6000),
          ("Calc_RBM_TCO_Plaus", 3000))]
