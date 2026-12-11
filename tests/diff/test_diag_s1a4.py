"""asw/diag/diag_s1a4.c against the assembly it replaced (diag_s1a4.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the factor at
1A4H and at 1A6H mostly its xor_routine sum (see test_mem_cppwm), else
random. NVM_Save_s1a4 passes the address of its stack word to the
elevated write, which records it in bl_exec_src_ptr (0E7A4H). The
pointer and the sum in the stack word are compared (the bootloader
copies the bytes later).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "7e8c67b"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    data = bytes(rng.getrandbits(8) for _ in range(2))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x1A4] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("NVM_Restore_s1a4", 3000), ("Set_maf_fac_alti_mmv_7a6", 50), )] + \
        [Case("NVM_Save_s1a4", inputs, returns=(), runs=1000, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
