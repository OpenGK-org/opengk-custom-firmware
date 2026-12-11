"""asw/tcu/tcu_s5aa.c against the assembly it replaced (tcu_s5aa.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the flag bytes
at 5AAH and 5AEH (often 40h/10h, or another value) with mostly their
xor_routine sums after them (see test_mem_cppwm). The saves' recorded
source address (bl_exec_src_ptr) is left out (the C's stack frame is not
the assembly's); the sum in the stack word is compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "61c880d"     # last commit with the assembly version

BLK = 0xD400


def rec(rng, good):
    data = bytes([rng.choice((good, good, 2, 8, rng.getrandbits(8))), rng.getrandbits(8)])
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    return data + s.to_bytes(2, "little")


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         BLK + 0x5AA: rec(rng, 0x40), BLK + 0x5AE: rec(rng, 0x10)}
    for n in ("lv_ecu_stat", "lv_conf_mis", "abs_def", "lv_asr_req"):
        x = rng.getrandbits(16)
        if n == "lv_ecu_stat" and rng.random() < 0.7:
            x &= ~4
        v[ram(n)] = x.to_bytes(2, "little")
    return v


M = [(0xE7A4, 0xE7A6)]
TESTS = [Case("NVM_Restore_s5aa", inputs, returns=(), runs=2000),
         Case("NVM_Save_s5aa", inputs, returns=(), runs=300, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Reset_lv_conf_mis_59c", inputs, returns=(), runs=50),
         Case("NVM_Restore_s5ae", inputs, returns=(), runs=2000),
         Case("NVM_Save_s5ae", inputs, returns=(), runs=300, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Reset_lv_conf_mis_69a", inputs, returns=(), runs=50),
         Case("Reset_CAN_AsrAbs", inputs, returns=(), runs=50)]
