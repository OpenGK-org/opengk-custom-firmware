"""asw/cp/cp_purge_3.c against the assembly it replaced (cp_purge_3.a66).

The three near functions are called near (Case.near). The states are
their values (0-4 and others), the timers near the calibrated limits,
the flag words often mostly clear (so the long conditions get through)
and the lambda controller's words near the limits; the maps are the
image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("t_ast_min_cp", "t_ast", "t_cp", "t_cp_ad_1", "cl_mmv", "cp_fuel_lim", "cp_flow_lim",
         "lam_bank_1_lam_up_ti_lam", "prs_cps", "cl_mmv_norm_purge_end",
         "lam_bank_1_lam_up_lam_up_carrier", "cp_flow", "lam_bank_1_lam_up_lam_mv")
FLAGS = ("lv_cp_act", "lv_fcut_fast", "state_out_act", "lv_act_diagcps", "lv_cp_set_close",
         "lv_inh_int_puc_1", "lv_cam_ad_di_ivvt", "lv_ast", "lv_pl", "lv_cdn_diag_maf_dif_ch_int")
BYTES = ("conf_cp", "tco_st", "tco", "n_32", "maf_word_byte_1_", "tia", "pat_inh_iv")
CAL_W = ("c_cl_min_cp", "c_t_1_cp", "c_t_2_cp", "c_t_min_cp", "c_ti_t_ad_1", "c_lam_0_cp_min",
         "c_prs_max_1_cps", "c_prs_max_2_cps", "c_prs_max_3_cps", "c_ti_lam_min_cp")
CAL_B = ("c_n_cp_bol", "c_n_cp_tol", "c_tco_min_cp", "c_tia_min_cp")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF)) if rng.random() < 0.2 else rng.getrandbits(rng.choice((4, 8, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    for n in FLAGS:
        w = rng.getrandbits(16)
        if rng.random() < 0.6:
            w &= rng.getrandbits(16) & rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    if rng.random() < 0.5:
        v[ram("lam_bank_1_lam_up_lam_up_carrier")] = (rng.getrandbits(16) & ~0x1C | 1).to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 2, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("cp_t_state", "cp_state", "cp_norm_deac_state"):
        v[ram(n)] = rng.choice((0, 1, 2, 3, 4, 1, 2, 3, 0x103)).to_bytes(2, "little")
    c = {}
    for n in CAL_W:
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x10, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for n in CAL_B:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 0x80, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [
    Case("CanPurge_Set_TState", inputs, returns=(), runs=50),
    Case("Lookup_TI_AST_CP", inputs, returns=(), runs=300),
    Case("CanPurge_SetAct", inputs, returns=(), runs=50),
    Case("CanPurge_SetAct_3", inputs, returns=(), runs=6000),
    Case("CanPurge_State_Ctl", inputs, returns=(), runs=1000, near=True),
    Case("EvapEmission_Duration_TCP", inputs, returns=(), runs=3000, near=True),
    Case("CanPurge_Calc_Limits", inputs, returns=(), runs=6000, near=True),
]
