"""asw/plaus/plaus_tps.c against the assembly it replaced (plaus_tps.a66).

The counters near their calibrated limits (0 and equal included), the
lambda correction near the ratio window and signed against the MAF model
difference, the flag words random; the DTC records and the purge
diagnosis run as they are, with the pressure ring index 0-15 and the
event ring indexes random (full and not).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "60294fb"     # last commit with the assembly version

CTR = ("sum_maf_tps_plaus_1", "sum_maf_tps_plaus_diag_1", "sum_lam_plaus_diag_1", "sum_maf_tps_plaus_2",
       "sum_maf_tps_plaus_diag_2", "sum_lam_plaus_diag_2")


def w(rng):
    return rng.choice((0, 1, 2, 10, 100, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 300),
                       -rng.randrange(0, 300) & 0xFFFF, rng.getrandbits(16)))


def inputs(rng):
    wi = rng.randrange(32)
    v = {ram(n): w(rng).to_bytes(2, "little") for n in CTR + ("lam_bank_1_lam_up_ti_lam", "maf_mdl_dif")}
    v[ram("tq_mid_wr")] = bytes([wi])
    v[ram("tq_mid_rd")] = bytes([rng.choice(((wi + 1) & 31, rng.randrange(32)))])
    v[ram("idx_cp_prs_ring")] = bytes([rng.randrange(16)])
    for n in ("lv_amp_ad_rst", "state_lam_ctl", "lv_err_maf_tps_ratio_2", "lv_cam_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_inc_maf_tps_plaus_1", "c_inc_maf_tps_plaus_2", "c_sum_lam_plaus_max_diag_1",
              "c_sum_lam_plaus_max_diag_2", "c_sum_maf_tps_plaus_max", "c_sum_maf_tps_plaus_max_diag_1",
              "c_sum_maf_tps_plaus_max_diag_2", "c_lam_max_ratio", "c_lam_min_ratio"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Diag_MAF_TPS_Plaus_1", 5000), ("Diag_MAF_TPS_Plaus_2", 5000), ("DiagCP_Task_Group", 1000),
          ("Queue_DiagCP_Task_Group", 500))]
