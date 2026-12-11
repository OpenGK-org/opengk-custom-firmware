"""asw/mis/mis_b4.c against the assembly it replaced (mis_b4.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the flag byte
at 578H (often 0) and at 57AH mostly its xor_routine sum (see
test_mem_cppwm); t_ast around 300, the flags random. NVM_Save_s578's
recorded source address (bl_exec_src_ptr) is left out (the C's stack
frame is not the assembly's); the sum in the stack word is compared.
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
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         ram("t_ast"): rng.choice((299, 300, 0, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")}
    data = bytes(rng.choice((0, 0, 1, rng.getrandbits(8))) for _ in range(2))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x578] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "lv_ecu_stat", "lv_er_carb_b4"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("ClrBits_lv_er_carb_b4_c7c", 50), ("Set_lv_er_carb_b4", 2000), ("NVM_Restore_s578", 3000))] + \
        [Case("NVM_Save_s578", inputs, returns=(), runs=500, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
