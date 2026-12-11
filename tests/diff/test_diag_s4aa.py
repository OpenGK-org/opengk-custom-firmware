"""asw/diag/diag_s4aa.c against the assembly it replaced (diag_s4aa.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): 16h bytes at
4AAH (the flag byte at 4BEH often 0) and at 4C0H mostly their
xor_routine sum (see test_mem_cppwm). NVM_Save_s4aa's recorded source
address (bl_exec_src_ptr) is left out (the C's stack frame is not the
assembly's); the sum in the stack word is compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "1ddb394"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         ram("conf_ad_rst"): bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))])}
    data = bytearray(rng.getrandbits(8) for _ in range(0x16))
    data[0x14] = rng.choice((0, 0, 1, rng.getrandbits(8)))
    s = crc(bytes(data)) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x4AA] = bytes(data) + s.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat", "lv_conf_mis", "lv_iga_dif_max_er"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case("Restore_ER_Adapt", inputs, returns=(), runs=3000),
         Case("NVM_Save_s4aa", inputs, returns=(), runs=500, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
