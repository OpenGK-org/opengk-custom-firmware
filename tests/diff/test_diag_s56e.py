"""asw/diag/diag_s56e.c against the assembly it replaced (diag_s56e.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the bytes at
56EH and 574H and after each mostly their xor_routine sum (see
test_mem_cppwm).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "431bd21"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    a = bytes(rng.getrandbits(8) for _ in range(4))
    b = bytes(rng.getrandbits(8) for _ in range(2))
    sa = crc(a) if rng.random() < 0.7 else rng.getrandbits(16)
    sb = crc(b) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x56E] = a + sa.to_bytes(2, "little") + b + sb.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("NVM_Restore_s56e", 3000), ("NVM_Restore_s574", 3000), ("Restore_Loop_s56e", 50),
          ("Restore_Loop_s574", 50))]
