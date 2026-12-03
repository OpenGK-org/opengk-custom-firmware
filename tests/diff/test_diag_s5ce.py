"""asw/diag/diag_s5ce.c against the assembly it replaced (diag_s5ce.a66).

The NVM block (diag_f890/f892) is in RAM (page 3, 0D400H): the two flag
bytes at 5CEH (often 0) and at 5D0H mostly their xor_routine sum (see
test_mem_cppwm). NVM_Save_s5ce's recorded source address
(bl_exec_src_ptr) is left out: the bootloader copies later, and the C's
stack word may sit elsewhere (compiler issue 36).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "5f8d2d2"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("diag_f890"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("diag_f892"): (3).to_bytes(2, "little")}
    data = bytes(rng.choice((0, 0, 1, rng.getrandbits(8))) for _ in range(2))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x5CE] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "can_fd58"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case("NVM_Restore_s5ce", inputs, returns=(), runs=3000),
         Case("ClrBits_lv_amp_ad_rst_d76", inputs, returns=(), runs=50),
         Case("NVM_Save_s5ce", inputs, returns=(), runs=500, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),))]
