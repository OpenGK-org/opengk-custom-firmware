"""asw/cod.c against the assembly it replaced (cod.a66).

The bitmaps (0F854H, 0D70AH, 0F862H, 0F870H) are random RAM; the coding
gates random, ready_dc_ctr near the calibrated sum. R9 points to a RAM
buffer (0D600H): OBD_Build_DTC_List writes the DTC list through the
caller's R9.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3738886"     # last commit with the assembly version


def inputs(rng):
    v = {"R9": 0xD600, ram("ready_dc_ctr"): bytes([rng.choice((0, 1, 2, 5, rng.getrandbits(8)))])}
    for n in ("lv_conf_mis", "lv_pl"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    if rng.random() < 0.4:
        v["cal"] = {cal("c_sum_dc_ready"): bytes([rng.choice((0, 1, 2, 5, rng.getrandbits(8)))])}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Init_Fault_Table_1", 300), ("Calc_Ready_DC_Ctr", 300), ("Init_Fault_Table_2", 300),
          ("Diag_Coding_MAF_TPS_Plaus", 2000))]
