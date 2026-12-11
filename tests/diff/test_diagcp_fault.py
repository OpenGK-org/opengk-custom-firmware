"""Part of asw/diagcp/diagcp_intr.c against vap.a66, which it came from.

The result (R12) 0, 1, 2 or a random byte (every caller loads a word
constant 0-2), conf_diagcp 2 or not, eol_state 1 or not, the purge values
on the part-load time's limits, the flag words and state random.
DiagCP_Calc_DtpDyw: the tank pressure and its last value, the limit (R12)
around their step; RL4 and R5 (the limit, which a caller reads later)
compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with this in vap.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    cl, rf = rng.getrandbits(16), rng.getrandbits(16)
    v = {"R12": rng.choice((0, 1, 2, 2, 3, rng.getrandbits(8))),   # every caller: MOV R12,#0-2
         ram("conf_diagcp"): b(rng.choice((2, 1, rng.getrandbits(8)))),
         ram("eol_state_diagcp"): b(rng.choice((1, 0, 2, rng.getrandbits(8)))),
         ram("cl_mmv"): w(cl), ram("rel_flow_cps"): w(rf),
         ram("state_diagcp"): b(rng.getrandbits(8)),
         ram("intr_state_diagcp"): w(rng.getrandbits(16)),
         ram("maf_pwm_base"): w(rng.getrandbits(16)),
         "cal": {cal("c_cl_mmv_pl_diagcp"): w(rng.choice((cl, cl + 1, rng.getrandbits(16)))),
                 cal("c_rel_flow_min_cp_diagcp"): w(rng.choice((rf, rf - 1, rng.getrandbits(16))))}}
    for k in ("state_out_req", "lv_err_maf_tps_ratio_2", "lv_act_diagcps", "lv_diagcp_cdn_nok"):
        v[ram(k)] = w(rng.getrandbits(16))
    return v


def dyw(rng):
    """the pressure and its last value random or near each other, the limit
    (R12) around their step"""
    p = rng.randint(-0x8000, 0x7FFF)
    q = rng.choice((p + rng.randint(-40, 40), rng.randint(-0x8000, 0x7FFF)))
    step = abs(((q >> 1) + (p >> 1)) - p)
    return {ram("dtp_sword"): w(p), ram("dtp_sword_old"): w(q),
            "R12": rng.choice((step, step + 1, step - 1, rng.getrandbits(16))) & 0xFFFF,
            ram("lv_err_maf_tps_ratio_2"): w(rng.getrandbits(16))}


TESTS = [Case("DiagCP_SetFaultState", inputs, returns=(), near=True, runs=3000),
         Case("DiagCP_Calc_DtpDyw", dyw, returns=("RL4", "R5"), near=True, runs=3000)]
