"""asw/diag/diag_s1ce.c against the assembly it replaced (diag_s1ce.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H; the offset's
bits 14/15 either way): 2AH bytes at 1CEH mostly with their xor_routine
sum at 1F8H (see test_mem_cppwm); lv_ecu_stat bit 2 random. The save's
recorded source address (bl_exec_src_ptr) is left out (the C's stack frame
is not the assembly's); every elevated write the save makes is compared
(watch: offset, page, length and the bytes written, the sum's included).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "aff07a5"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    data = bytes(rng.getrandbits(8) for _ in range(0x2A))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    return {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
            ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
            BLK + 0x1CE: data + s.to_bytes(2, "little"),
            ram("lv_ecu_stat"): rng.getrandbits(16).to_bytes(2, "little")}


M = [(0xE7A4, 0xE7A6)]
EW = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)
TESTS = [Case("NVM_Restore_s1ce_MisCtr", inputs, returns=(), runs=2000),
         Case("NVM_Save_s1ce_MisCtr", inputs, returns=(), runs=300, ram_mask=M, watch=EW),
         Case("Calc_LS_Down_OBD2_Mod6", inputs, returns=(), runs=200)]
