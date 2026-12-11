"""asw/vls/vls_down_2.c against the assembly it replaced (vls_down_2.a66).

p_lam_bank1 points to a structure in RAM (0CE00H; 0D800H and up is
flash). The two state bytes (+180H, +190H) on their states or random;
the rear and front signals, their extremes and counters around the
calibrated limits (set in calibration) and each other, including exactly
on them; the flag words
random with the gates mostly open. Diag_Cat_Eff_Ena (comm_lsh.a66) runs
as it is, its conditions met in most runs (so the state machines go past
it); the DTC routines run as they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "925a9ab"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    vls = rng.getrandbits(10)
    near = lambda x, d=8: (x + rng.randint(-d, d)) if rng.random() < 0.7 else rng.getrandbits(16)  # noqa: E731
    cw = {n: rng.getrandbits(10) for n in ("c_vls_down_diag_min", "c_vls_down_hys", "c_vls_afl_thd_diag_ls_down",
                                           "c_vls_afr_thd_diag_ls_down", "c_vls_up_max_purge_vld",
                                           "c_vls_down_pue_diag_ls_down", "c_vls_down_pue_diag_min")}
    cw.update({n: rng.getrandbits(16) for n in ("c_maf_kgh_min_puc_down_diag", "c_maf_kgh_max_puc_down_diag",
                                                "c_maf_int_puc_beg_pue_diag", "c_maf_int_vls_down_pue")})
    cb = {n: rng.getrandbits(8) for n in ("c_fac_vls_down_diag_max", "c_fac_vls_down_diag_min",
                                          "c_sum_vls_down_diag_min", "c_cycnr_vls_down_max",
                                          "c_ctr_end_vls_down_diag_pue", "c_ctr_max_vls_down_diag_pue")}
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x96: w(vls), BANK + 0x66: w(near(cw["c_maf_int_puc_beg_pue_diag"])),
         BANK + 0x6A: w(near(cw["c_vls_up_max_purge_vld"])),
         BANK + 0x180: b(rng.choice((1, 2, 4, 8, 0x10, 0x20, rng.getrandbits(8)))),
         BANK + 0x182: w(rng.choice((near(vls, 30), cw["c_vls_down_diag_min"], cw["c_vls_down_diag_min"] + 1))),
         BANK + 0x184: w(rng.choice((near(vls, 30), vls - cw["c_vls_down_hys"]))),
         BANK + 0x186: b(rng.choice((0, 0xFE, 0xFF, rng.getrandbits(8)))),
         BANK + 0x188: w(rng.getrandbits(16)),
         BANK + 0x18A: b(rng.choice((0xFE, 0xFF, cb["c_sum_vls_down_diag_min"], rng.getrandbits(8)))),
         BANK + 0x18C: w(rng.getrandbits(16)), BANK + 0x18E: b(near(cb["c_cycnr_vls_down_max"], 1)),
         BANK + 0x190: b(rng.choice((1, 2, 4, 4, rng.getrandbits(8)))),
         BANK + 0x191: b(rng.choice((0xFF, cb["c_ctr_end_vls_down_diag_pue"] - 1, rng.getrandbits(8)))),
         BANK + 0x192: b(rng.choice((0, 0xFE, 0xFF, cb["c_ctr_max_vls_down_diag_pue"], rng.getrandbits(8)))),
         BANK + 0x194: w(near(cw["c_vls_down_pue_diag_ls_down"])),
         BANK + 0x198: w(near(cw["c_vls_down_pue_diag_min"])), BANK + 0x19A: w(rng.getrandbits(10)),
         BANK + 0x19C: w(rng.getrandbits(10)),
         ram("maf_kgh"): w(rng.choice((near(cw["c_maf_kgh_min_puc_down_diag"]), near(cw["c_maf_kgh_max_puc_down_diag"]),
                                       rng.getrandbits(16)))),
         ram("maf_kgh_min_puc"): w(rng.getrandbits(16)),
         ram("maf_int_pue"): w(near(cw["c_maf_int_vls_down_pue"], 100)),
         ram("div_ls_diag_10a"): b(rng.choice((0, 0, 1))),
         ram("conf_cat_eff"): b(rng.choice((1, 1, 0))),
         "cal": {**{cal(n): w(x) for n, x in cw.items()}, **{cal(n): b(x) for n, x in cb.items()}}}
    for n in ("state_cat_diag", "lv_inh_fsd_cp", "lv_pl", "lv_err_pres_mwss", "lv_cam_ad_di_ivvt", "dtc_grp_lam",
              "lv_lam_lim_1_err", "dtc_st_grp_cp", "lv_cps_err", "ls_down_cur_carrier", "state_lam_ctl", "state_lam_ctl2"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        v[ram("state_cat_diag")] = w(int.from_bytes(v[ram("state_cat_diag")], "little") & ~0x100)
        v[ram("lv_inh_fsd_cp")] = w(int.from_bytes(v[ram("lv_inh_fsd_cp")], "little") | 2)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") | 4)
    if rng.random() < 0.8:
        # Diag_Cat_Eff_Ena's conditions met, so the state machines run
        v[ram("ls_down_cur_carrier")] = w(int.from_bytes(v[ram("ls_down_cur_carrier")], "little") | 1)
        v[BANK + 0x106] = w(4)
        v[ram("tco")] = b(rng.randint(1, 255))
        v[ram("vs")] = b(rng.getrandbits(8))
        v[ram("lv_cat_diag_cond")] = b(rng.randint(1, 255))
        v[ram("lv_cat_diag_inh_1")] = w(rng.getrandbits(16) & ~0x40)
        v["cal"].update({cal("c_tco_min_cat"): b(0), cal("c_vs_min_cat"): b(0), cal("c_vs_max_cat"): b(0xFF),
                         cal("c_temp_cat_min_ls_down_diag"): b(0)})
    if rng.random() < 0.25:
        # the purge check's step 4 with a missed rich step (counted at +192H)
        v[BANK + 0x190] = b(4)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~4)
        v[ram("lv_inh_fsd_cp")] = w((int.from_bytes(v[ram("lv_inh_fsd_cp")], "little") & ~0xA000) | 0x1000)
        v[ram("state_cat_diag")] = w(int.from_bytes(v[ram("state_cat_diag")], "little") & ~0x2000)
        v[BANK + 0x194] = w(0)
        v[BANK + 0x198] = w(0)
        v[ram("maf_int_pue")] = w(0xFFFF)
        v["cal"][cal("c_vls_down_pue_diag_ls_down")] = w(rng.randint(1, 0x3FF))
        v["cal"][cal("c_vls_down_pue_diag_min")] = w(rng.randint(0x400, 0xFFFF))
        v["cal"][cal("c_maf_int_vls_down_pue")] = w(rng.getrandbits(15))
    return v


TESTS = [Case("Diag_Cat_Eff_VlsDown", inputs, returns=(), runs=8000),
         Case("Diag_FSD_CP_VlsDown", inputs, returns=(), runs=8000),
         Case("Calc_LS_Down_OBD2_PUC", inputs, returns=(), runs=300),
         Case("Diag_DTC_P0140", inputs, returns=(), runs=2000)]
