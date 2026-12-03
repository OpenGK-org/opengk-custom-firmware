"""asw/tooth/tooth_ac_2.c against the assembly it replaced (tooth_ac_2.a66).

The flag words random (every bit tested is either way about half the
time); the refrigerant pressure around its cut-off thresholds and their
hysteresis, ambient, battery and coolant around the start limits (all set
in calibration); the gear-shift delay 0, 1 or random. The request delay
(AccInDelay_SetIfLonger, in C) runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "6acc5e2"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    c = {n: rng.getrandbits(8) for n in ("c_acp_max_rly_accout_off", "c_acp_max_hys",
                                         "c_acp_min_rly_accout_off", "c_acp_min_hys",
                                         "c_tam_min_acc_st", "c_vb_min_acc_st", "c_hys_tam_acc_st")}
    c["c_t_accout_st_act"] = rng.choice((0, rng.getrandbits(8)))
    acp = rng.choice((c["c_acp_max_rly_accout_off"], c["c_acp_max_rly_accout_off"] - c["c_acp_max_hys"],
                      c["c_acp_min_rly_accout_off"], c["c_acp_min_rly_accout_off"] + c["c_acp_min_hys"],
                      rng.getrandbits(8))) + rng.randint(-1, 1)
    tam = c["c_tam_min_acc_st"] + rng.randint(-1, 3)
    v = {ram("conf_acp"): b(rng.choice((0, 1, 1, rng.getrandbits(8)))), ram("acp"): b(acp),
         ram("tam"): b(tam), ram("vb"): b(c["c_vb_min_acc_st"] + rng.randint(-1, 3)),
         ram("tco"): b(tam + rng.choice((0, c["c_hys_tam_acc_st"], rng.getrandbits(8))) + rng.randint(-1, 1)),
         ram("t_gs_act_dly"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         "cal": {cal(n): b(x) for n, x in c.items()}}
    v["cal"][cal("c_t_gs_act_dly")] = w(rng.choice((0, 1, rng.getrandbits(16))))
    for n in ("lv_crk_tooth_err", "lv_asr_req", "lv_act_aj", "state_out_fault", "state_out_diag",
              "state_out_req", "lv_conf_mis", "abs_def", "lv_cdn_diag_maf_dif_ch_int", "lv_pl"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("AcComp_PressureCutoff", inputs, returns=(), runs=6000),
         Case("AcComp_AccIn_Reset", inputs, returns=(), runs=500),
         Case("Calc_GS_Act_Delay", inputs, returns=(), runs=3000),
         Case("AcComp_StartCond", inputs, returns=(), runs=3000),
         Case("Clr_Out_AJ", inputs, returns=(), runs=500),
         Case("Set_Out_AJ", inputs, returns=(), runs=1000)]
