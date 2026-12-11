"""asw/diag/diag_s5c6.c against the assembly it replaced (diag_s5c6.a66).

p_vs_meas points to a RAM record (0D600H) whose +4 points to the pulse
counter (0D610H); the state byte 0/1/random, the OBD and configuration
flags random. The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H)
with six bytes at 5C6H and mostly their xor_routine sum at 5CCH (see
test_mem_cppwm). The saves' recorded source address (bl_exec_src_ptr) is
left out (the C's stack frame is not the assembly's); the sum in the
stack word is compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "0642506"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         ram("p_vs_meas"): (0xD600).to_bytes(2, "little"), 0xD604: (0xD610).to_bytes(2, "little"),
         0xD610: rng.getrandbits(16).to_bytes(2, "little"),
         ram("state_km_mil_on"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
         ram("conf_vs"): bytes([rng.choice((0, 3, rng.getrandbits(8)))]),
         ram("conf_cp"): bytes([rng.choice((0, 1))]),
         ram("vs_fac"): rng.choice((0, 1, 1000, rng.getrandbits(16))).to_bytes(2, "little")}
    data = bytes(rng.getrandbits(8) for _ in range(6))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x5C6] = data + s.to_bytes(2, "little")
    for n in ("lv_ecu_stat", "obd_sf", "lv_fcut_fast"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


M = [(0xE7A4, 0xE7A6)]
TESTS = [Case("NVM_Save_s1fa", inputs, returns=(), runs=300, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Calc_Fcut_State", inputs, returns=(), runs=5000),
         Case("NVM_Restore_s5c6", inputs, returns=(), runs=2000),
         Case("NVM_Save_s5c6", inputs, returns=(), runs=300, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)),
         Case("Reset__ctr_km_mil_on_166", inputs, returns=(), runs=50)]
