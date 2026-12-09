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
its words not 0, or random. The RAM driver's runners (the program and
erase routines) run the real drivers on the simulated flash, see write()
and erase().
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


# the application's hooks around the driver (page 0A0462H's far pointers,
# called when bl_mode_status_flags bit 5 is clear): RAM stubs that count
# their calls in words at 0C5C0H/0C5C2H
HOOK_A, HOOK_B, HOOK_N = 0xC5A0, 0xC5B0, 0xC5C0
SRC = 0xC600


def counter(at):
    a = at.to_bytes(2, "little")
    return b"\xf2\xf4" + a + b"\x06\xf4\x01\x00" + b"\xf6\xf4" + a + b"\xdb\x00"


def armed(rng):
    """the driver's arming bytes (0E7BCH-0E7BFH) valid mostly, the hooks
    stubbed, bl_mode_status_flags random"""
    return {0xE7BC: bytes([rng.choice((0x53, 0x65, 0x53, 0x65, rng.getrandbits(8))),
                           rng.choice((0xAC, 0x96, 0xAC, 0x96, rng.getrandbits(8))),
                           rng.choice((0xCA, 0xCA, 0xCA, rng.getrandbits(8))),
                           rng.choice((0x35, 0x35, 0x35, rng.getrandbits(8)))]),
            0xA0462: w(HOOK_A) + w(0) + w(HOOK_B) + w(0),
            HOOK_A: counter(HOOK_N), HOOK_B: counter(HOOK_N + 2), HOOK_N: bytes(4),
            0xFD0A: w(rng.getrandbits(16)), 0xC178: w(rng.getrandbits(16)), 0xC18C: bytes([rng.getrandbits(8)])}


def write(rng):
    """the program routine: a target in the bootloader's blank 8 KB sectors
    (084000H-087FFFH), partly patched with random data (the same in both
    images) or erased, its start odd or even, lengths 0-64, the source in
    RAM (0C600H, a byte before it too); those sectors compared"""
    v = armed(rng)
    target = 0x84000 + rng.randrange(0x40)
    if v[0xE7BC][0] == 0x53 and rng.random() < 0.4:
        # data in the way: only a write armed with 53H checks for it (one
        # armed with 65H would program over it, the flash would never
        # report done, and the driver's timeout waits for the watchdog)
        at = target + rng.randrange(-4, 0x48)
        v[at] = bytes([rng.choice((0xFE, 0x00, rng.getrandbits(8)))])
    n = rng.choice((0, 1, 2, 5, 16, 40, rng.randrange(65)))
    if v[0xE7BC][0] == 0x53 and rng.random() < 0.2:
        v[target + n] = bytes([rng.choice((0xFE, 0x00))])       # just past the length: not checked
    v.update({0xE7A0: w(target) + w(target >> 16) + w(SRC + rng.randrange(8)) + w(n),
              SRC - 8: bytes(rng.getrandbits(8) for _ in range(88))})
    return v


def erase(rng):
    """the erase routine on one of the bootloader's blank 8 KB sectors
    (084000H, 086000H), both patched with random data first, or below
    4000H (refused)"""
    v = armed(rng)
    target = rng.choice((0x84000, 0x86000)) + rng.choice((0, 0x100, rng.randrange(0x2000)))
    if v[0xE7BC][1] == 0x96 or rng.random() < 0.1:
        # an erase armed with 96H samples the supply (ADC channel 1, 2A0H in
        # the simulator) and resets the chip above 0C4H: those go below
        # 4000H (the chip's first sector, 080000H), which the driver refuses
        # before it erases or samples
        target = rng.randrange(0x4000)
    target &= ~1                        # the driver reads a word there: odd traps (ILLOPA)
    v.update({0xE7A0: w(target) + w(target >> 16), 0x84000: bytes(rng.getrandbits(8) for _ in range(64)),
              0x86000: bytes(rng.getrandbits(8) for _ in range(64))})
    return v


# 0E7A8H/0E7AAH: the driver's tick count and timer mark, from the timer at
# 0FE52H: they depend on how many instructions ran before the driver did
FLASH = dict(returns=(), memory=[(0x84000, 0x88000)], max_instructions=5_000_000, ram_mask=[(0xE7A8, 0xE7AC)])

GUARDS = ("BL_Flash_Guard_Bank9_Pre_RetOk", "BL_Flash_Guard_Bank9_Post_RetOk", "BL_Flash_Guard_Bank10_Pre_RetOk",
          "BL_Flash_Guard_Bank10_Post_RetOk", "BL_Flash_GuardStub_RetOk_5", "BL_Flash_GuardStub_RetOk_6",
          "BL_Flash_GuardStub_RetOk_7", "BL_Flash_GuardStub_RetOk_8")

TESTS = [Case(g, returns=("RL4",), runs=20) for g in GUARDS] + [
    Case("BL_Flash_RunDriverAtAddr", regs, returns=(), watch=(DRIVER,), stubs=(DRIVER,), runs=300),
    Case("Elevated_Write_Routine_Wrapper", regs, returns=(), watch=(ELEVATED,), stubs=(ELEVATED,), runs=300),
    Case("BL_Flash_RunDriverOverAddrTable", table, returns=("RL4",), watch=(DRIVER,), stubs=(DRIVER,), near=True,
         runs=2000),
    Case("BL_Download_Setup", setup, returns=("RL4",), near=True, runs=2000),
    Case("KWP_BL_SID_37_RequestTransferExit", exit37, returns=(), runs=1500),
    Case("Elevated_Write_Routine", write, runs=300, **FLASH),
    Case("BL_Flash_RamDriver_CopyExecWipe", erase, runs=40, **dict(FLASH, max_instructions=20_000_000))]
