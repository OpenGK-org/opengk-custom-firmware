"""asw/comm/comm_obd2.c against the assembly it replaced (comm_obd2.a66).

Each function (far). The cycle bounds: the carrier 0, 1 or random, the filtered
minimum and maximum random, equal or the maximum below the minimum. The
reset and its gate: the flag words random (obd_sf bit 13 either way).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4594e2d"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def cycnr(rng):
    lo = rng.getrandbits(16)
    return {ram("lam_bank_1_ls_up_obd2_struct_ls_up_obd2_carrier"): w(rng.choice((0, 0, 0, 1, rng.getrandbits(16)))),
            ram("lam_bank_1_ls_up_vls_mmv_min"): w(lo),
            ram("lam_bank_1_ls_up_vls_mmv_max"): w(rng.choice((lo, lo + rng.getrandbits(12), rng.getrandbits(16))))}


def flags(rng):
    return {ram(k): w(rng.getrandbits(16)) for k in ("state_cat_diag", "lv_act_diagcps", "obd_sf")}


TESTS = [Case("Calc_LS_Up_OBD2_CycNr", cycnr, returns=(), runs=2000),
         Case("Calc_LS_Up_OBD2_Freq", flags, returns=(), runs=100),
         Case("LS_Up_OBD2_Freq_Gated", flags, returns=(), runs=300)]
