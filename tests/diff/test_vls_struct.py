"""asw/vls/vls_struct.c against the assembly it replaced (vls_struct.a66).

p_lam_bank1 points to a structure in RAM (0CE00H; 0D800H and up is
flash). The front and rear signals (+6AH, +96H), the internal resistances
(+0C6H, +0E8H), their last values and the counters (+114H..+122H) around
the calibrated limits (set in calibration) and each other, including on
them; the result words (+110H, +112H) on their values; the flag words
random with the gates mostly open. The DTC routines run as they are on
random RAM; the DTC records' done bytes with bit 5 or not.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "fd8f29a"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    near = lambda x, d=2: (x + rng.randint(-d, d)) & 0xFFFF if rng.random() < 0.7 else rng.getrandbits(16)  # noqa: E731
    cw = {n: rng.getrandbits(10) for n in ("c_vls_up_max_diag", "c_vls_up_min_diag", "c_r_up_max_ls_scg",
                                           "c_vls_up_afl_diag", "c_vls_up_afr_diag", "c_r_up_min_vls_up_oc",
                                           "c_vls_up_min_puc", "c_vls_dif_bol_tol_min", "c_vls_down_min_diag",
                                           "c_r_down_max_ls_scg", "c_vls_down_max_diag", "c_vls_down_afl_diag",
                                           "c_vls_down_afr_diag", "c_r_down_min_ls_oc", "c_vls_down_min_puc",
                                           "c_maf_int_min_vls_up_diag", "c_maf_int_max_vls_up_diag",
                                           "c_maf_int_min_vls_down_diag", "c_maf_int_max_vls_down_diag",
                                           "c_temp_min_ls_up", "c_temp_cat_down_ls_ready")}
    cb = {n: rng.getrandbits(4) for n in ("c_t_dly_lam_lim_vls_diag", "c_t_dly_cps_close_vls_diag",
                                          "c_t_lam_lim_aft_lscl", "c_t_dly_vls_up_oc_diag",
                                          "c_t_dly_vls_down_min_diag", "c_t_vls_down_min_scg",
                                          "c_t_dly_vls_down_oc_diag", "c_t_vls_cyc_max_stk")}
    cb.update({n: rng.getrandbits(8) for n in ("c_tco_min_lam_lim_diag", "c_lam_temp_min_cat_dly",
                                               "c_abc_inc_vls_up", "c_abc_max_vls_up", "c_abc_inc_vls_up_puc",
                                               "c_abc_max_vls_up_puc", "c_abc_inc_vls_up_stk",
                                               "c_abc_max_vls_up_stk", "c_abc_inc_vls_down",
                                               "c_abc_max_vls_down", "c_abc_inc_vls_down_puc",
                                               "c_abc_max_vls_down_puc")})
    cb["c_abc_inc_vls_down_puc"] = rng.randint(1, 255)          # a divisor
    up = rng.choice(list(cw[n] for n in ("c_vls_up_max_diag", "c_vls_up_min_diag", "c_vls_up_afl_diag",
                                         "c_vls_up_afr_diag", "c_vls_up_min_puc")))
    down = rng.choice(list(cw[n] for n in ("c_vls_down_min_diag", "c_vls_down_max_diag", "c_vls_down_afl_diag",
                                           "c_vls_down_afr_diag", "c_vls_down_min_puc")))
    ctr = lambda n: b(rng.choice((cb[n], cb[n] - 1, cb[n] + 1, 0, 0xFF, rng.getrandbits(8))))  # noqa: E731
    e6 = rng.getrandbits(16)
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x6A: w(near(up)), BANK + 0x96: w(near(down)),
         BANK + 0xC6: w(near(rng.choice((cw["c_r_up_max_ls_scg"], cw["c_r_up_min_vls_up_oc"])))),
         BANK + 0xE8: w(near(rng.choice((cw["c_r_down_max_ls_scg"], cw["c_r_down_min_ls_oc"])))),
         BANK + 0xC4: w(rng.getrandbits(16)), BANK + 0x11E: w(rng.getrandbits(16)),
         BANK + 0xE6: w(e6), BANK + 0x11C: w(rng.choice((e6, rng.getrandbits(16)))),
         BANK + 0x11A: w(rng.choice((e6, rng.getrandbits(16)))),
         BANK + 0x66: w(near(rng.choice((cw["c_maf_int_min_vls_up_diag"], cw["c_maf_int_max_vls_up_diag"],
                                         cw["c_maf_int_min_vls_down_diag"], cw["c_maf_int_max_vls_down_diag"])))),
         BANK + 0x110: w(rng.choice((1, 2, 3, 4, rng.getrandbits(16)))),
         BANK + 0x112: w(rng.choice((1, 2, 3, rng.getrandbits(16)))),
         BANK + 0x114: ctr("c_t_dly_vls_up_oc_diag") + ctr("c_t_dly_vls_down_oc_diag")
         + ctr("c_t_dly_vls_down_min_diag") + ctr("c_t_vls_down_min_scg")
         + ctr("c_t_dly_lam_lim_vls_diag") + ctr("c_t_dly_cps_close_vls_diag"),
         BANK + 0x120: b(rng.choice((0x0E, 0x0C, 0x0A, 0x06, rng.getrandbits(8)))),
         BANK + 0x121: b(rng.choice((0x0E, 0x0C, 0x0A, 0x06, rng.getrandbits(8)))),
         BANK + 0x122: ctr("c_t_lam_lim_aft_lscl"),
         BANK + 0x106: w(rng.choice((4, 4, rng.getrandbits(16)))),
         BANK + 0x6D: ctr("c_t_vls_cyc_max_stk") + ctr("c_t_vls_cyc_max_stk"),
         BANK + 0x76: w(rng.getrandbits(10)), BANK + 0x78: w(rng.getrandbits(10)),
         BANK + 0x0A: w(rng.getrandbits(16)), BANK + 0x12: w(rng.getrandbits(16)), BANK + 0x14: w(rng.getrandbits(16)),
         BANK + 0x1E: w(rng.getrandbits(16)),
         ram("tco"): b(rng.getrandbits(8)), ram("lv_cat_diag_cond"): b(rng.getrandbits(8)),
         ram("teg_dyn"): w(near(cw["c_temp_min_ls_up"])), ram("temp_cat_word"): w(near(cw["c_temp_cat_down_ls_ready"])),
         ram("lsh_up_bank_1_state_lsh_up"): w(rng.choice((4, 4, rng.getrandbits(16)))),
         ram("cp_state"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("cp_tra_state"): w(rng.choice((0, 0, rng.getrandbits(16)))),
         ram("conf_lam"): b(rng.choice((0, 1, 1))), ram("conf_cat_eff"): b(rng.choice((1, 1, 0))),
         ram("dtc_vls_down_rst"): b(rng.choice((0xFF, 0xFE, rng.getrandbits(8)))),
         ram("dtc_st_vls_up"): b(rng.choice((1, 2, 4, rng.getrandbits(8)))),
         ram("dtc_st_vls_down"): b(rng.choice((1, 2, 4, rng.getrandbits(8)))),
         "cal": {**{cal(n): w(x) for n, x in cw.items()}, **{cal(n): b(x) for n, x in cb.items()}}}
    for rec in (0xD1DA, 0xD1E8, 0xD1F6, 0xD204, 0xD212, 0xD220, 0xD22E, 0xD23C, 0xD2C8):
        v[rec + 10] = b(rng.choice((0x20, 0, rng.getrandbits(8))))
    for n in ("lv_ecu_stat", "state_lam_ctl", "state_lam_ctl2", "lv_cps_err", "lv_cam_ad_di_ivvt", "lv_lam_lim_1_err",
              "lv_inh_fsd_cp", "lv_inh_int_puc_1", "lv_cp_set_close", "dtc_ncpl_1_", "dtc_nena_1_", "obd_mode06_avail2",
              "lv_pl", "ls_down_cur_carrier", "state_cat_diag", "lv_cat_diag_inh_1", "dtc_ncpl_2_"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.8:
        v[ram("lv_cam_ad_di_ivvt")] = w(int.from_bytes(v[ram("lv_cam_ad_di_ivvt")], "little") & ~0x200)
        v[ram("state_lam_ctl")] = w(int.from_bytes(v[ram("state_lam_ctl")], "little") | 1)
        v[ram("lv_cps_err")] = w(int.from_bytes(v[ram("lv_cps_err")], "little") & ~0x60)
        v[ram("lv_inh_int_puc_1")] = w(rng.getrandbits(16) & rng.getrandbits(16))
    if rng.random() < 0.5:
        # the gates of the power-up-cut and stuck checks (dd1f6, dd204, dd22e) open
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") | 4)
        v[ram("state_lam_ctl2")] = w(int.from_bytes(v[ram("state_lam_ctl2")], "little") | 0x2100)
        v[ram("ls_down_cur_carrier")] = w(int.from_bytes(v[ram("ls_down_cur_carrier")], "little") | 1)
        v[ram("lv_cam_ad_di_ivvt")] = w(int.from_bytes(v[ram("lv_cam_ad_di_ivvt")], "little") & ~0x200)
        v[ram("lsh_up_bank_1_state_lsh_up")] = w(4)
        v[BANK + 0x106] = w(4)
        lo, hi = rng.randint(0, 0x200), rng.randint(0x300, 0x3FF)
        v["cal"].update({cal(n): w(lo) for n in ("c_maf_int_min_vls_up_diag", "c_maf_int_min_vls_down_diag")})
        v["cal"].update({cal(n): w(hi) for n in ("c_maf_int_max_vls_up_diag", "c_maf_int_max_vls_down_diag")})
        v[BANK + 0x66] = w(rng.randint(lo + 1, hi - 1))
        v[BANK + 0x12] = w(-1000)
        v[BANK + 0x14] = w(1000)
        v[BANK + 0x0A] = w(rng.randint(-999, 999))
        v["cal"][cal("c_t_vls_cyc_max_stk")] = b(10)
        v[BANK + 0x6D] = bytes((rng.randrange(10), rng.randrange(10)))
    r = rng.random()
    flag = lambda n, set_=0, clr=0: w((int.from_bytes(v[ram(n)], "little") | set_) & ~clr)  # noqa: E731
    if r < 0.2:
        # dd220 down to its short-to-ground check, the resistance on its limit
        v[ram("state_lam_ctl")] = flag("state_lam_ctl", 1)
        v[ram("ls_down_cur_carrier")] = flag("ls_down_cur_carrier", 1)
        v[ram("state_cat_diag")] = flag("state_cat_diag", 0, 0x2000)
        v[ram("lv_inh_int_puc_1")] = flag("lv_inh_int_puc_1", 0, 0x8000)
        v[ram("lv_cat_diag_cond")] = b(0xFF)
        v["cal"][cal("c_lam_temp_min_cat_dly")] = b(0)
        v[BANK + 0x0A] = w(0)
        v[BANK + 0x1E] = w(0)
        v[BANK + 0x12] = w(-1000)
        v[BANK + 0x14] = w(1000)
        v[BANK + 0x116] = b(cb["c_t_dly_vls_down_min_diag"])
        v[BANK + 0x117] = b(cb["c_t_vls_down_min_scg"])
        v[BANK + 0x11C] = w(e6 + 1)
        v[BANK + 0x96] = w(cw["c_vls_down_min_diag"] - rng.randint(1, 5))
        v[BANK + 0xE8] = w(cw["c_r_down_max_ls_scg"] + rng.randint(-1, 1))
    elif r < 0.4:
        # dd212 to its resistance check (bit 3, the signal not above its minimum)
        v[ram("lv_ecu_stat")] = flag("lv_ecu_stat", 0x800)
        v[ram("state_lam_ctl")] = flag("state_lam_ctl", 0x8019, 4)
        v[ram("lv_cps_err")] = flag("lv_cps_err", 0, 0x60)
        v[ram("lv_cam_ad_di_ivvt")] = flag("lv_cam_ad_di_ivvt", 0, 0x200)
        v[ram("lv_lam_lim_1_err")] = flag("lv_lam_lim_1_err", 0, 0x2000)
        v[ram("tco")] = b(0xFF)
        v["cal"][cal("c_tco_min_lam_lim_diag")] = b(0)
        v[BANK + 0x6A] = w(cw["c_vls_up_min_diag"] - rng.randint(0, 3))
        v[BANK + 0xC6] = w(cw["c_r_up_max_ls_scg"] + rng.randint(-1, 1))
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Diag_DTC_VLS_Up_Circuit", 8000), ("Diag_DTC_VLS_Down", 8000), ("Diag_DTC_VLS_Up_C", 4000),
          ("Diag_DTC_VLS_Up_PUC", 3000), ("Diag_DTC_VLS_Up_Stk", 3000), ("Diag_DTC_VLS_Down_PUC", 3000),
          ("Diag_DTC_VLS_Up", 1000), ("Set_lv_cps_err", 300), ("Check_fd66_Stub", 200),
          ("Check_CatStruct_Stub", 200))]
