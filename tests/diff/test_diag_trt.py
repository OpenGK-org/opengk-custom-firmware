"""asw/diag/diag_trt.c against the assembly it replaced (diag_trt.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H): the three run
time copies at 0/2/4 mostly in step, the serial number at 00AH mostly the
calibration header's (0A0050H..53H, low nibbles) with its xor_routine sum
at 00CH, and the two bytes at 56AH mostly with their sum at 56CH (see
test_mem_cppwm).

Calc_TRT_Word isn't run: it starts with the bootloader's BL_Arm_Exec_Magic
and then every module's NVM restore. Its 45 calls, their order, the R12/R13
of BL_Arm_Exec_Magic and DTC_Calc_Activation_MIL, the conditions around
them and its own stores were compared with the assembly's by reading the
disassembly (identical).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "3d64d49"     # last commit with the assembly version

REPO = os.path.join(os.path.dirname(__file__), "..", "..")
FLASH = open(os.path.join(REPO, "build", "out", "opengk01.bin"), "rb").read()  # at 80000H
SERIAL = 0
for b in FLASH[0x20050:0x20054]:
    SERIAL = SERIAL << 4 | (b & 15)

BLK = 0xD400


def summed(rng, data):
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    return data + s.to_bytes(2, "little")


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    w0 = rng.getrandbits(16)
    w2 = rng.choice(((w0 + 1) & 0xFFFF, rng.getrandbits(16)))
    w4 = rng.choice(((w0 + 2) & 0xFFFF, (w2 + 1) & 0xFFFF, rng.getrandbits(16)))
    v[BLK] = b"".join(w.to_bytes(2, "little") for w in (w0, w2, w4))
    ser = SERIAL if rng.random() < 0.6 else rng.getrandbits(16)
    v[BLK + 0x0A] = summed(rng, ser.to_bytes(2, "little"))
    v[BLK + 0x56A] = summed(rng, bytes(rng.getrandbits(8) for _ in range(2)))
    for n in ("lv_ecu_stat", "lv_pl"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case("NVM_Restore_s00c", inputs, returns=(), runs=2000),
         Case("Calc_TRT_Upd", inputs, returns=(), runs=3000),
         Case("NVM_Restore_s56a", inputs, returns=(), runs=2000)]
