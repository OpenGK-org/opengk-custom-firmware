"""KWP_BL_SID_27_SecurityAccess (bsw/boot_secacc.c) against the assembly it
replaced (bootloader.a66).

The lockout byte (0E79DH) with bit 2 (seed requests allowed) mostly; the
request at 0C600H: the sub-function the levels' (page 0's table at 4D0H:
0FDH, 01H) or their keys' (+1) or random, then the key: the level's stored
key (page 0 after the seed, patched random the same in both images: the
Siemens level's seed at 3F5CH, 4 bytes, the Hyundai level's at 3E01H, 2) or
one byte off; the message length what the step expects or not; the
sub-function state 0, 0FFH, a level's or random, the seed length 0-2, 4 or
random, the level 0 or 1 (a level beyond reads page 0 past its tables,
which differs between the images), the unlocked bits and the fail count
random; GrantFromFlashFlags and SetPenaltyDelay run.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "7ed0b44"       # last commit with the assembly version

REQ = 0xC600
KEYS = {0: (0x3F5C, 4), 1: (0x3E01, 2)}     # the seeds; the key follows


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    level = rng.choice((0, 1))
    seed, n = KEYS[level]
    key = bytes(rng.getrandbits(8) for _ in range(n))
    stored = {("linear", seed): bytes(rng.getrandbits(8) for _ in range(n)) + key}
    sub = rng.choice((0xFD, 0x01, 0xFE, 0x02, rng.getrandbits(8)))
    k = bytearray(key)
    if rng.random() < 0.3 and k:
        k[rng.randrange(len(k))] ^= 1 << rng.randrange(8)
    req = bytes([sub]) + bytes(k) + bytes(rng.getrandbits(8) for _ in range(8))
    sklen = rng.choice((n, n, 0, 1, 2, 4, rng.getrandbits(8)))   # 1: a 3-byte key message, too short
    v = {0xE79D: bytes([rng.getrandbits(8) | (4 if rng.random() < 0.85 else 0)]),
         0xE79A: w(rng.getrandbits(16)),
         0xE550: w(REQ), REQ: req,
         0xE548: w(rng.choice((2, sklen + 2, sklen + 2, 3, rng.getrandbits(16)))),
         0xE661: bytes([rng.getrandbits(8)]),
         0xE65D: bytes([rng.getrandbits(8)]),
         0xE766: bytes([rng.choice((0, 0xFF, 0xFC, 0xFD, 0x00, 0x01, rng.getrandbits(8)))]),
         0xE767: bytes([sklen & 0xFF]),
         0xE768: bytes([level]),
         0xE7C2: bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))]),
         ("linear", 0x3FBE): bytes([rng.choice((0xFF, 0, rng.getrandbits(8)))]),
         ("linear", 0x3E00): bytes([rng.choice((0xFF, 0, rng.getrandbits(8)))])}
    v.update(stored)
    return v


TESTS = [Case("KWP_BL_SID_27_SecurityAccess", inputs, returns=(), runs=3000)]
