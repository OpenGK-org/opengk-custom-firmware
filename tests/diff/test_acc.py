"""asw/acc.c against the assembly it replaced (asw/acc.a66).

The inputs are the RAM variables, the timers (often at 0 and FFh, the
divider near 100) and the flag words; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("tqi_gs_req", "tqi_av_ems_prev", "tqi_asr_req", "tqi_av", "tqi_ems",
         "tq_dif_p_d_fast_is", "tqi_ref_iga", "eff_lamb_av", "tqi_ref", "eff_iga_min",
         "tq_loss_acc", "tq_loss_acc_z", "tq_loss_acc_ramp", "tq_dif_is_ad_acc",
         "lv_ast", "lv_asr_act", "lv_asr_req", "lv_pl", "lv_act_aj", "lv_im_acin")
BYTES = ("t_acc_fast", "t_acc_slow", "t_acc_slow_div", "conf_acp", "tia", "acp", "n_32")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        b = rng.choice((0, 1, 0x62, 0x63, 0x64, 0xFE, 0xFF)) if rng.random() < 0.4 else rng.getrandbits(8)
        v[ram(n)] = bytes([b])
    if rng.random() < 0.3:      # the ramp at its target
        v[ram("tq_loss_acc_ramp")] = rng.randbytes(2)
    if rng.random() < 0.4:
        v["cal"] = {cal("c_tq_loss_acc_lgrd"): rng.choice((0, 1, 0x100, 0xFFFF)).to_bytes(2, "little")}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TQI_AV_EMS", 3000), ("Reset_t_acc_fast_862", 200), ("Calc_TQ_Loss_Acc", 6000))]
