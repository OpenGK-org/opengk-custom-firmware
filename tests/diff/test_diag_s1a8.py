"""asw/diag/diag_s1a8.c against the assembly it replaced (diag_s1a8.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): six bytes at
1A8H and at 1AEH mostly their xor_routine sum (see test_mem_cppwm).
NVM_Save_s1a8's recorded source address (bl_exec_src_ptr) and the sum
it points at are compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "4e98b67"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         ram("conf_ad_rst"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}
    data = bytes(rng.getrandbits(8) for _ in range(6))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x1A8] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case("NVM_Restore_s1a8", inputs, returns=(), runs=3000),
         Case("Tail_f0c400c_918", inputs, returns=(), runs=100),
         Case("NVM_Save_s1a8", inputs, returns=(), runs=500, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
