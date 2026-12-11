"""asw/imob/imob_smartra_4.c against the assembly it replaced
(imob_smartra_4.a66).

The NVM block pointer (nvm_blk_off/f892) is random; the elevated write only
records its arguments (compared as RAM) before calling the bootloader.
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
            ram("lv_conf_mis"): rng.getrandbits(16).to_bytes(2, "little"),
            ram("lv_ecu_stat"): 0}


TESTS = [Case("SMARTRA_disable", inputs, returns=(), runs=200),
         Case("SMARTRA_Save_data_to_EEPROM", inputs, returns=(), runs=1000, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),))]
