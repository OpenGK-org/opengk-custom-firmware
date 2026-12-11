"""asw/maf/maf_tps.c against the assembly it replaced (maf_tps.a66).

The MAF, speed and throttle values near the calibrated limits, the
monitor counters near theirs (0 included), the flag words random (the
fault bits sparse at times); the maps are the image's. The plausibility
monitors and DTC records run as they are, with the pressure ring index
0-15.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "18ac79e"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 2, 0x100, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 0x1000),
                       -rng.randrange(0, 0x400) & 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")


def b(rng):
    return bytes([rng.choice((0, 1, 2, 4, 0x20, 0x80, 0xFF, rng.getrandbits(8)))])


def inputs(rng):
    v = {}
    for n in ("maf_kgh_mes", "tps_grd_sam", "tps_seg", "maf_max_tot", "maf_cyl_stk", "maf_mes", "maf_mdl_dif",
              "ar_red_dif_rel", "n_C93C", "n_sp_is", "tps_av", "sum_maf_tps_plaus_diag_1",
              "sum_maf_tps_plaus_diag_2", "lam_bank_1_lam_up_ti_lam"):
        v[ram(n)] = w(rng)
    for n in ("n_32", "res_isa_2", "res_isa_1", "obd_ff_ctl", "dtc_abc_maf", "tps_mes", "ctr_cycnr_opg_lim_isa", "tco"):
        v[ram(n)] = b(rng)
    for n in ("lv_ecu_stat", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_dur_igc_0_err", "lv_cps_err",
              "lv_err_tps_det", "lv_amp_ad_rst", "lv_cam_err", "lv_lam_lim_1_err", "lv_err_maf_tps_ratio_2",
              "state_lam_ctl"):
        x = rng.getrandbits(16)
        if rng.random() < 0.5:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    v[ram("idx_cp_prs_ring")] = bytes([rng.randrange(16)])
    c = {}
    for n in ("c_fac_ratio_max", "c_fac_ratio_max_diag", "c_fac_ratio_min", "c_fac_ratio_min_diag",
              "c_n_max_maf_diag", "c_n_min_maf_diag", "c_n_min_ratio_chk", "c_tps_max_ratio",
              "c_cycnr_opg_lim_isa"):
        if rng.random() < 0.3:
            c[cal(n)] = b(rng)
    for n in ("c_maf_max_diag", "c_maf_min_diag", "c_sum_maf_tps_plaus_max_diag_2",
              "c_sum_maf_tps_plaus_min_diag_2", "c_ar_red_dif_rel_opg_lim_isa", "c_tps_grd_tra"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Reset_sum_maf_tps_plaus_diag_2_9f0", inputs, returns=(), runs=200),
         Case("Diag_MAF_Sensor", inputs, returns=(), runs=3000),
         Case("Diag_MAF_TPS_Ratio", inputs, returns=(), runs=6000)]
