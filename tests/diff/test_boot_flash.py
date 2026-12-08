"""bsw/boot_flash.c against the assembly it replaced (bootloader.a66).

The guard stubs. The driver runners and the elevated write's wrapper with
R12-R15 random: the RAM driver's copy-and-run (BL_Flash_RamDriver_CopyExecWipe)
and Elevated_Write_Routine return at once and are watched, the parameters
they get (0E7A0H-0E7A6H) compared in RAM. The table loop: 0-5 addresses in
RAM (page 3) or page 0 (patched the same in both images), the count's high
byte random, bl_mode_status_flags random (bit 8, the driver's result, as the
stubbed driver leaves it). The download's set-up: the programming state 2 or
random, its substate 0 or random, bl_mode_status_flags bit 5, the
operation's address and size (0E7AEH-0E7B5H) in a program or calibration
area, in RAM or random, the MTOS driver's state 1, 0, 2 or random. 37H: the
session state 0, 5 or random, the length 1 or not, the size left 0, one of
its words not 0, or random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "22f2c76"     # last commit with the assembly version

DRIVER = "BL_FLASH_RAMDRIVER_COPYEXECWIPE"
ELEVATED = "ELEVATED_WRITE_ROUTINE"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def regs(rng):
    return {"R12": rng.getrandbits(16), "R13": rng.getrandbits(16), "R14": rng.getrandbits(16),
            "R15": rng.getrandbits(16), 0xFD0A: w(rng.getrandbits(16))}


def table(rng):
    n = rng.randint(0, 5)
    data = b"".join(w(rng.getrandbits(16)) + w(rng.choice((0xA, 0xB, 9, rng.getrandbits(16)))) for _ in range(6))
    v = regs(rng)
    if rng.random() < 0.5:
        v[0xC300] = data
        off, page = 0x0300 | rng.choice((0, 0xC000)), 3
    else:
        v[("linear", 0x0300)] = data
        off, page = 0x0300 | rng.choice((0, 0x4000)), 0
    v.update({"R12": off, "R13": page, "R14": rng.getrandbits(8) << 8 | n})
    return v


def setup(rng):
    v = regs(rng)
    bank = rng.choice((0x9, 0xA, 0xF, 0xC0, 0x00, rng.getrandbits(8)))
    v.update({0xE7C1: bytes([rng.choice((2, 2, 1, rng.getrandbits(8)))]),
              0xE7C4: bytes([rng.choice((0, 0, rng.getrandbits(8)))]),
              0xE7AE: w(rng.getrandbits(16)) + bytes([bank]),
              0xE7B2: w(rng.choice((0, 0x100, rng.getrandbits(16)))) + w(rng.choice((0, 0, 1, rng.getrandbits(16)))),
              0xC18D: bytes([rng.choice((1, 1, 0, 2, rng.getrandbits(8)))])})
    return v


def exit37(rng):
    v = setup(rng)
    v.update({0xE7C5: bytes([rng.choice((0, 5, 0, rng.getrandbits(8)))]),
              0xE548: w(rng.choice((1, 1, 2, rng.getrandbits(16)))),
              0xE7B2: rng.choice((b"\0\0\0\0", b"\0\0\0\0", b"\0\0\1\0", b"\1\0\0\0",
                                  bytes(rng.getrandbits(8) for _ in range(4))))})
    return v


GUARDS = ("BL_Flash_Guard_Bank9_Pre_RetOk", "BL_Flash_Guard_Bank9_Post_RetOk", "BL_Flash_Guard_Bank10_Pre_RetOk",
          "BL_Flash_Guard_Bank10_Post_RetOk", "BL_Flash_GuardStub_RetOk_5", "BL_Flash_GuardStub_RetOk_6",
          "BL_Flash_GuardStub_RetOk_7", "BL_Flash_GuardStub_RetOk_8")

TESTS = [Case(g, returns=("RL4",), runs=20) for g in GUARDS] + [
    Case("BL_Flash_RunDriverAtAddr", regs, returns=(), watch=(DRIVER,), stubs=(DRIVER,), runs=300),
    Case("Elevated_Write_Routine_Wrapper", regs, returns=(), watch=(ELEVATED,), stubs=(ELEVATED,), runs=300),
    Case("BL_Flash_RunDriverOverAddrTable", table, returns=("RL4",), watch=(DRIVER,), stubs=(DRIVER,), near=True,
         runs=2000),
    Case("BL_Download_Setup", setup, returns=("RL4",), near=True, runs=2000),
    Case("KWP_BL_SID_37_RequestTransferExit", exit37, returns=(), runs=1500)]
