"""bsw/boot_secacc.c against the assembly it replaced (bootloader.a66).

The lockout byte (0E79DH) random, often with one or two of its bits 0-3;
the delay (0E79AH) 0, 1, 2, small or random; the two auto-grant fuses in
page 0 (3FBEH, 3E00H) FFh, 0 or random; SetPenaltyDelay's R12 with its low
byte 0, 1 or random under a random high byte.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "ae67462"     # last commit with the assembly version


def state(rng):
    lock = rng.getrandbits(8)
    if rng.random() < 0.6:
        lock = rng.choice((0, 1, 2, 4, 8, 9, 0x0A, 0x0C, 5, 3)) | (rng.getrandbits(8) & 0xF0 if rng.random() < 0.3 else 0)
    delay = rng.choice((0, 1, 2, 3, 10, rng.randrange(20), rng.getrandbits(16)))
    fuse = lambda: bytes([rng.choice((0xFF, 0xFF, 0, rng.getrandbits(8)))])     # noqa: E731
    return {0xE79D: bytes([lock]), 0xE79A: delay.to_bytes(2, "little"),
            ("linear", 0x3FBE): fuse(), ("linear", 0x3E00): fuse(),
            0xE65D: bytes([rng.getrandbits(8)])}


def penalty(rng):
    v = state(rng)
    v["R12"] = rng.getrandbits(8) << 8 | rng.choice((0, 1, 2, rng.getrandbits(8)))
    return v


TESTS = [Case("KWP_SecAccess_GrantFromFlashFlags", state, returns=(), runs=500),
         Case("KWP_SecAccess_SetPenaltyDelay", penalty, returns=(), runs=1000),
         Case("KWP_SecAccess_PenaltyTick", state, returns=(), runs=2000),
         Case("BL_Toggle_e79d_bit3", state, returns=(), runs=200),
         Case("BL_Set_e79d_bit3", state, returns=(), runs=200),
         Case("BL_Read_e79d_flag", state, returns=("RL4",), runs=300),
         Case("KWP_BL_IsCommsUnlocked_e79d_b2", state, returns=("RL4",), runs=300)]
