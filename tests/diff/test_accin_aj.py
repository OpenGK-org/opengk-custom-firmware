"""asw/accin/accin_aj.c against the assembly it replaced (accin_aj.a66).

The delays are random words with small values and zeros; R12 of
AccInDelay_SetIfLonger is near t_accin_dly. It returns in USR0.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 2, 0xFFFF, rng.randrange(0, 50), rng.getrandbits(16)))


def inputs(rng):
    v = {ram("t_accin_dly"): w(rng).to_bytes(2, "little"),
         ram("t_accin_off_dly"): w(rng).to_bytes(2, "little")}
    for n in ("lv_act_aj", "state_out_req", "lv_im_p8_p7", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    t = int.from_bytes(v[ram("t_accin_dly")], "little")
    v["R12"] = rng.choice((0, t, (t + 1) & 0xFFFF, (t - 1) & 0xFFFF, w(rng)))
    return v


TESTS = [
    Case("AcComp_OffDelay_Tick", inputs, returns=(), runs=500),
    Case("AcComp_Out_Off_Delay", inputs, returns=(), runs=1000),
    Case("Clr_Out_AJ_2", inputs, returns=(), runs=500),
    Case("AccInDelay_SetIfLonger", inputs, returns=("USR0",), runs=3000),
]
