"""asw/cfa.c against the assembly it replaced (cfa.a66).

The fan state (vs_state_cfa, state_cfa_1, the stage request and change
delay, the low-stage hold) 0-4 or random; speeds and temperatures around
their limits (set in calibration); the flag words random with the power
latch bits either way. Calc_VS_STATE_CFA's jump-table arms are reached
through it (the assembly's arms end in its tail, so they aren't called on
their own here).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c59a170"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    c = {n: rng.getrandbits(8) for n in ("c_vs_1_cfa", "c_vs_2_cfa", "c_vs_3_cfa", "c_tco_on_cfa_es",
                                         "c_tco_max_rly_fan_m")}
    c.update({n: rng.getrandbits(5) for n in ("c_vs_hys_1_cfa", "c_vs_hys_2_cfa", "c_tco_hys_cfa")})
    c["c_t_dur_low_hys"] = rng.choice((0, 1, 5, rng.getrandbits(8)))
    toff = rng.getrandbits(16)
    st = lambda: b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8))))  # noqa: E731
    v = {ram("vs"): b(rng.choice((c["c_vs_1_cfa"], c["c_vs_2_cfa"], c["c_vs_3_cfa"],
                                 c["c_vs_3_cfa"] - c["c_vs_hys_2_cfa"], rng.getrandbits(8))) + rng.randint(-1, 1)),
         ram("tco"): b(rng.choice((c["c_tco_on_cfa_es"], c["c_tco_max_rly_fan_m"], rng.getrandbits(8)))
                       + rng.randint(-1, 1)),
         ram("tia"): b(rng.getrandbits(8)),
         ram("vs_state_cfa"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))),
         ram("vs_state_cfa_prev"): b(rng.choice((0, 1, 2))),
         ram("state_cfa_is"): st(), ram("state_cfa_is_prev"): st(), ram("state_cfa"): st(),
         ram("state_cfa_1"): st(), ram("state_cfa_new"): st(),
         ram("t_cfa_rtd"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("t_cfa_low_hys"): b(rng.choice((0, c["c_t_dur_low_hys"], rng.getrandbits(8)))),
         ram("tco_hys_cfa"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("tmr_cfa_after_run"): w(rng.choice((0, 0, 1, rng.getrandbits(16)))),
         ram("pwl_dly_ctr"): b(rng.choice((0, 1, 0xFF, rng.getrandbits(8)))),
         ram("conf_acp"): b(rng.choice((0, 1))), ram("state_acp"): b(rng.choice((0, 1, 2, 3, 4))),
         ram("t_ast"): w(rng.choice((toff, toff + 1, rng.getrandbits(16)))),
         "cal": dict({cal(n): b(x) for n, x in c.items()}, **{})}
    v["cal"][cal("c_t_off_cfa_st")] = w(toff)
    for n in ("lv_cdn_diag_maf_dif_ch_int", "lv_cam_err", "lv_lam_lim_1_err", "lv_acp_err", "lv_im_acin",
              "lv_im_p8_p7", "lv_act_cle_slv_ivvt", "state_out_fault", "state_out_req", "state_out_diag"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.6:
        for n in ("lv_cam_err", "lv_lam_lim_1_err", "lv_acp_err"):
            v[ram(n)] = w(0)
    return v


TESTS = [Case("Set_lv_cdn_diag_maf_dif_ch_int", inputs, returns=(), runs=300),
         Case("Reset_state_cfa_is_92a", inputs, returns=(), runs=100),
         Case("Calc_VS_STATE_CFA", inputs, returns=(), runs=10000)]
