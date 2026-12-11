"""asw/comm/comm_s63a.c against the assembly it replaced (comm_s63a.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the request
and its retry count at 63AH/63BH (0, 3 or random) and at 63CH mostly
their xor_routine sum (see test_mem_cppwm); lv_ecu_stat bit 2 set in some
runs. NVM_Save_s63a: each elevated write's address, length and data
recorded, the sum's xor_routine call, and the recorded source address
(bl_exec_src_ptr) with the sum it points at. RetC_90000_160: R4:R5.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "e5eb26b"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    data = bytes((rng.choice((0, 1, rng.getrandbits(8))), rng.choice((0, 2, 3, 4, 0xFF, rng.getrandbits(8)))))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x63A] = data + s.to_bytes(2, "little")
    v[ram("lv_ecu_stat")] = (rng.getrandbits(16) & ~rng.choice((4, 4, 0))).to_bytes(2, "little")
    v[ram("ccp_engine_flags")] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case("NVM_Restore_s63a", inputs, returns=(), runs=3000),
         Case("NVM_Save_s63a", inputs, returns=(), runs=300,
              watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"), "XOR_ROUTINE")),
         Case("RetC_90000_160", returns=("R4", "R5"), runs=10)]
