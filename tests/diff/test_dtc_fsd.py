"""asw/dtc/dtc_fsd.c against the assembly it replaced (dtc_fsd.a66).

The flag words random (lv_cam_ad_di_ivvt bit 9, the hold, often clear),
the group words and the counter random; the DTC records run as they are
on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "19bc2d6"     # last commit with the assembly version


def inputs(rng):
    v = {ram("sum_obd_diag_ram_sum_cat_eff_1_diag"): bytes([rng.choice((0, 0xFE, 0xFF, rng.getrandbits(8)))])}
    for n in ("lv_inh_fsd_cp", "lv_act_diagcps", "lv_err_pres_mwss", "lv_lam_lim_1_err", "lv_cps_err",
              "dtc_st_grp_cp", "dtc_grp_lam"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    h = rng.getrandbits(16)
    if rng.random() < 0.7:
        h &= ~(1 << 9)
    v[ram("lv_cam_ad_di_ivvt")] = h.to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Diag_DTC_TCO_Lam", 1000), ("Diag_Cat_Eff_SetDTC", 1000), ("Diag_CP_FSD_SetDTC", 4000),
          ("Diag_DTC_Cat_Eff", 1000), ("Diag_DTC_O2_0", 1000), ("Diag_DTC_P1134", 1000),
          ("Diag_DTC_O2H_0", 1000), ("Diag_DTC_O2H_1", 1000), ("Diag_DTC_FSD", 1000))]
