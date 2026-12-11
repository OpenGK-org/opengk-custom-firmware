"""asw/vin.c against the assembly it replaced (vin.a66).

Set_Conf_VIN_Diag runs with its gates mostly open (lv_ecu_stat bit 9, the
MIL family sample 3, the coding byte random) and random R8, which
Find_Fmy_Slot uses when 44h isn't in the freeze-frame list; the list
entries stay below 60h (the DTC table, see comm_record). The VIN is the
image's (page 0).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677d150"     # last commit with the assembly version


def inputs(rng):
    v = {0xC3DB: bytes(rng.choice((0x44, rng.randrange(0, 0x60))) for _ in range(5)),
         "R8": rng.randrange(0, 5) if rng.random() < 0.7 else rng.getrandbits(16)}
    f = rng.getrandbits(16)
    if rng.random() < 0.8:
        f |= 1 << 9
    v[ram("lv_ecu_stat")] = f.to_bytes(2, "little")
    e = rng.getrandbits(16)
    if rng.random() < 0.7:
        e &= ~(1 << 11)
    v[ram("lv_crk_tooth_err")] = e.to_bytes(2, "little")
    v[ram("lv_ecu_err")] = rng.getrandbits(16).to_bytes(2, "little")
    v[ram("conf_mil_fmy_sam")] = bytes([rng.choice((3, 3, 3, 0, rng.getrandbits(8)))])
    v[ram("fmy_f_anz")] = bytes([rng.randrange(0, 6)])
    if rng.random() < 0.5:
        v["cal"] = {cal("c_conf_vin_diag"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Reset_Cam_Edge_Diag", 300), ("Set_Dc341_ec8", 50), ("Reset_lv_crk_tooth_err_ece", 50),
          ("Set_Conf_VIN_Diag", 3000))]
