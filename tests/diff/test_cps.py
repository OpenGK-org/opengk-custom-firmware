"""asw/cps.c against the assembly it replaced (cps.a66).

The purge configuration 0 in some runs, lv_fcut_fast bit 14 either way
(the duty runs every other call), the purge active or not, the duty and
its limits around 24Dh and 7DB2h; the flow values, delay states and
time constants random (the time constant curves constant in some runs);
the adaptation's step 0-3 or random with the purge, pressure, flow and
lambda values on its limits, its memory 0 or not. R9 (the caller's, see
cps.c) random, R6-R9 compared after the call.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=16):
    return rng.choice((x - 1, x, x + 1, rng.getrandbits(bits))) & ((1 << bits) - 1)


def inputs(rng):
    c = {}
    v = {"R9": rng.getrandbits(16)}
    for n in ("lv_fcut_fast", "lv_cp_act", "lv_act_diagcps", "state_out_act", "state_out_req",
              "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("rel_flow_cps", "cppwm", "amp", "map", "maf_cyl", "flow_sp_cps_ext", "cp_flow_lim",
              "cppwm_add_ad", "rel_flow_cps_av", "rel_flow_cps_dly", "rel_flow_cps_dly_mmv", "maf_cps_dly",
              "maf_cps_dly_2", "maf_cps_dly_2_mmv", "maf_cps_dly_z1", "maf_cps_dly_2_z1", "rel_flow_cps_av_z2", "rel_flow_cps_dly_z1",
              "rel_flow_cps_av_z1", "cps_pwm_base", "flow_cor_cps", "flow_cor_cps_old", "cl_mmv", "t_cps_ad",
              "cppwm_ad_mem", "prs_cps"):
        v[ram(n)] = w(rng.choice((0, rng.getrandbits(16), rng.getrandbits(rng.choice((4, 8, 12))))))
    v[ram("conf_cp")] = b(rng.choice((0, 1, 1, rng.getrandbits(8))))
    v[ram("cppwm_cps_test")] = b(rng.choice((4, 0xFB, rng.getrandbits(8))))
    v[ram("cps_ad_step_ctr")] = b(rng.choice((0, 1, 2, 3, rng.getrandbits(8))))
    v[ram("cp_state")] = w(rng.choice((4, 4, 3, rng.getrandbits(16))))
    c[cal("lc_cps_ad_ena")] = b(rng.choice((0, 1, 1)))
    c[cal("c_cppwm_as")] = w(rng.choice((0, rng.getrandbits(16))))
    # the adaptation's limits on their values
    cl, fc, prs, t, ad = (int.from_bytes(v[ram(n)], "little")
                          for n in ("cl_mmv", "flow_cor_cps", "prs_cps", "t_cps_ad", "cppwm_add_ad"))
    for k, x in (("c_cl_ad_max_cps", cl), ("c_cl_ad_max_hys_cps", cl), ("c_cl_ad_min_cps", cl),
                 ("c_flow_ad_max_cps", fc), ("c_t_ad_max_cps", t), ("c_cppwm_ad_max", ad)):
        c[cal(k)] = w(near(rng, x))
    c[cal("c_prs_ad_max_cps")] = w(rng.choice(((prs - 1) & 0xFFFF, prs, 0x8000, rng.getrandbits(16))))
    if rng.random() < 0.3:
        c[cal("ip_t_dly_cppwm__n_32")] = w(rng.getrandbits(rng.choice((4, 8, 16)))) * 6
        c[cal("ip_t_dly_cp__maf_cyl")] = w(rng.getrandbits(rng.choice((4, 8, 16)))) * 6
    v["cal"] = c
    return v


P = ("R6", "R7", "R8", "R9")
TESTS = [Case("CanPurge_Reset", inputs, returns=(), near=True, runs=100),
         Case("CanPurge_Calc_PWM_Prs", inputs, returns=(), preserves=P, runs=6000),
         Case("Call_CanPurge_Calc_PWM_Prs", inputs, returns=(), preserves=P, runs=300),
         Case("Init_CPS_CPPWM", inputs, returns=(), runs=100),
         Case("CanPurge_Calc_PWM", inputs, returns=(), near=True, preserves=P, runs=3000),
         Case("CPS_CPPWM_Control", inputs, returns=(), near=True, preserves=P, runs=3000),
         Case("CanPurgeSol_Adapt", inputs, returns=(), preserves=P, runs=6000)]
