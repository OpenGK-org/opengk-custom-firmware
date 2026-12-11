"""asw/diag/diag_s56e_2.c against the assembly it replaced (diag_s56e_2.a66).

The NVM block pointer (nvm_blk_off/f892) and the saved bytes are random; the
elevated write records its arguments (compared as RAM).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677d150"     # last commit with the assembly version


def inputs(rng):
    return {ram("nvm_blk_off"): rng.getrandbits(16).to_bytes(2, "little"),
            ram("nvm_blk_pag"): rng.getrandbits(16).to_bytes(2, "little"),
            ram("lv_ecu_stat"): 0}


TESTS = [Case("NVM_Save_s56e", inputs, returns=(), runs=1000, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("NVM_Save_s574", inputs, returns=(), runs=1000, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),))]
