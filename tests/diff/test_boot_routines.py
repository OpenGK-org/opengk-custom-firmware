"""bsw/boot_routines.c against the assembly it replaced (bootloader.a66).

The routines: both near. The programming state 2 or random, bl_mode_status_flags random
(bit 5, bit 7 the write's result), the download's substate 0 or random,
the target (0E7AEH, as test_boot_kwp_dl makes it: bank 9, banks 0AH-0FH,
page 0's 3E00H on, or random) so the classification gives the MTOS
driver's state 2, 1 or 0, the routine 0, 1 or random, crc_status random.
The application's signature (09FFF0H) and the program zone's start
(0A0000H) patched present, erased or wrong; the triple-stored blocks
(page 0's 3FE8H, the application's 0A0068H and 090010H) consistent or
not; the checks run on them. The RAM
flash driver's runs (BL_Flash_RunDriverAtAddr, for each of page 0's
addresses; the near loop over them runs) and the elevated write return at
once and are watched (the 4 bytes it would write, the exec magic it sees).

31H: the routine 00H-05H, 0FAH or random, the message length 2 or random,
the session 0, 5 or random, kwp_comms_flags bit 11 (a routine pending) and
the unlocked levels random, the session's preconditions as page 0's tables
say, crc_status random (bits 108H), 0E7C3H random; the routines run as
above, the levels' flags (BL_Routine_ProgramLevelFlag) and, while the
application runs, its BL_Exit_ProgSession (0A045EH) and page 0's 27AH
(BL_download_service_loop: it would not return) are stubbed and watched;
the MTOS loader's check runs on a random header (refused).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "a0b1ba2"       # last commit with the assembly version

WR = "Elevated_Write_Routine_Wrapper"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def target(rng):
    return rng.choice(((9, rng.randrange(0, 0xFFC0)), (rng.randrange(0x0A, 0x10), rng.randrange(0x10, 0xFFC0)),
                       (0, rng.randrange(0x3E00, 0x4000)), (rng.getrandbits(5), rng.getrandbits(16))))


def mark(rng, lo, hi):
    """a signature: present, erased or something else"""
    return rng.choice((w(lo) + w(hi), w(lo) + w(hi), b"\xff" * 4, w(rng.getrandbits(16)) + w(hi)))


def blocks(rng):
    """the three triple-stored blocks (page 0's at 3FE8H, the application's
    at 0A0068H and 090010H, by its pointers): consistent (each block's
    copies agree, block 0 = block 1 under mask FE00H, block 1 = block 2 under
    FCC0H: all good, 20H) or not"""
    if rng.random() < 0.4:
        return {("linear", 0x3FE8): bytes(rng.getrandbits(8) for _ in range(24))}
    x = bytearray(rng.getrandbits(8) for _ in range(16))
    b2 = bytes(x)
    b1 = bytearray(x[:12])
    for i in (6, 7, 10, 11):
        if rng.random() < 0.5:
            b1[i] = rng.getrandbits(8)
    b0 = bytearray(b1[:8])
    if rng.random() < 0.5:
        b0[7] = rng.getrandbits(8)
    if rng.random() < 0.2:                          # one mismatch the masks see
        b0[rng.randrange(7)] ^= 1
    return {("linear", 0x3FE8): bytes(b0) * 3, 0xA0068: bytes(b1) * 3, 0x90010: b2 * 3}


def inputs(rng):
    bank, off = target(rng)
    n = rng.choice((1, 2, 0x40, rng.getrandbits(16)))
    return {0xFD0A: w(rng.getrandbits(16)),
            0x9FFF0: mark(rng, 0x2442, 0x9048), 0xA0000: mark(rng, 0x4890, 0x4224),
            **blocks(rng),
            0xE7AE: w(off) + bytes([bank, 0]) + n.to_bytes(4, "little"),
            0xE7B6: w(rng.getrandbits(16)),
            0xE7BC: bytes(rng.getrandbits(8) for _ in range(4)),
            0xE7C1: bytes([rng.choice((2, 2, 2, 1, rng.getrandbits(8)))]),
            0xE7C4: bytes([rng.choice((0, 0, 0, 1, rng.getrandbits(8)))]),
            "R12": rng.choice((0, 1, 0, 1, rng.getrandbits(8) << 8 | rng.choice((0, 1)), rng.getrandbits(16)))}


def routine(rng):
    v = inputs(rng)
    v.update({0xFD00: w(rng.getrandbits(16)),
              0xE548: w(rng.choice((2, 2, 3, rng.getrandbits(16)))),
              0xE550: w(0xC600), 0xE552: w(0xC700),
              0xC600: bytes([rng.choice((0, 1, 2, 3, 4, 5, 0xFA, rng.getrandbits(8)))]) + bytes(7),
              0xE65C: bytes([rng.randrange(4), rng.choice((0, 2, 4, 6, rng.getrandbits(8)))]),
              0xE661: bytes([rng.getrandbits(8)]),
              0xE7C3: bytes([rng.choice((0, rng.getrandbits(8)))]),
              0xE7C5: bytes([rng.choice((0, 5, 5, rng.getrandbits(8)))]),
              0xC000: bytes(rng.getrandbits(8) for _ in range(0x16))})
    return v


SID31 = ((WR, "R12", "R15", "bytes"), (WR, 0xE7BC, 4), ("BL_Flash_RunDriverAtAddr", 2),
         ("BL_Routine_ProgramLevelFlag", 2), ("BL_Exit_ProgSession", 0), ("BL_download_service_loop", 0))
W = dict(watch=((WR, "R12", "R15", "bytes"), (WR, 0xE7BC, 4), ("BL_Flash_RunDriverAtAddr", 2)),
         stubs=(WR, "BL_Flash_RunDriverAtAddr"))
TESTS = [Case("BL_Routine_EraseOrInit", inputs, returns=("RL4",), runs=2000, near=True, **W),
         Case("BL_Routine_ComputeChecksum", inputs, returns=("R4",), runs=2000, near=True, **W),
         Case("KWP_BL_SID_31_StartRoutineByAddress", routine, returns=(), runs=3000,
              watch=SID31, stubs=tuple(n for n, *_ in SID31[2:]) + (WR,))]
