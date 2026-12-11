"""asw/mwss/mwss_vdif.c against the assembly it replaced (mwss_vdif.a66).

The NVM block pointer (nvm_blk_off/f892) points into RAM (page 3, 0D400H)
for the read, anywhere for the write (its arguments are compared as RAM);
the DTC records run on random RAM with the freeze-frame list (0C3DBH)
below 60h entries of the DTC table (see comm_record).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5))}
    for n in ("lv_ecu_stat", "lv_err_pres_mwss", "lv_cam_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Diag_DTC_MWSS", 3000), ("Calc_MWSS_Vdif", 300), ("NVM_Save_s642", 300),
          ("Calc_MWSS_Vdif_2", 1000))]
