"""asw/sched.c against the assembly it replaced (sched.a66).

lv_sched_diag_inh is random (bit 0 the gate), the voltages near the
calibrated window; the callees run as they are on random RAM, the
freeze-frame list (0C3DBH) below 60h entries of the DTC table and its
count (fmy_f_anz) 0-5, so OBD_Readiness_DTC reads only those: a random
count reaches ids past the DTC table, whose descriptors are the code
tables after it, which differ between the images.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version


def inputs(rng):
    v = {ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)]),
         0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5)),
         ram("fmy_f_anz"): bytes([rng.randrange(6)]),
         ram("lv_ecu_stat"): 0}
    for n in ("vb", "v_igk"):
        v[ram(n)] = bytes([rng.choice((0, 0x50, 0x80, 0x90, 0xA0, 0xFF, rng.getrandbits(8)))])
    c = {}
    for n in ("c_vb_min_diag", "c_vb_max_diag"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 0x50, 0x80, 0x90, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("FuelPump_Out_6", 500), ("vb_sub", 3000), ("Clr_Diag_fd62_RetStatus", 200),
          ("SMARTRA_Phase_Sync", 500), ("write_eeprom_ti_co_is", 500))] + \
        [Case("Clr_Diag_fd62_RetStatus", inputs, returns=("RL4",), runs=200)]
