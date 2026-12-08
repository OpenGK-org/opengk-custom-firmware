"""bsw/boot_kwp_timing.c against the assembly it replaced (bootloader.a66).

The request at 0C600H: the sub-function 0-3 or random, then a session
type's limits (81H, 82H, 85H) or one byte off or random; the response at
0C700H random; the message length 2, 7 or random; kwp_comms_flags bits 12
and 13 and bl_prog_comm_flags bit 13 random; the session type through
page 0's descriptor table (614H, patched in both images to point at RAM
0C580H, the type at the session index) 81H, 82H, 85H or random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "7ed0b44"       # last commit with the assembly version

REQ, OUT, TYPES = 0xC600, 0xC700, 0xC580
LIMITS = {0x81: (4, 1, 0x0A, 0x14, 0), 0x82: (0x0C, 1, 0, 1, 0), 0x85: (0, 0x0C, 0x0A, 0x78, 0)}


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    idx = rng.randrange(8)
    types = bytearray(rng.choice((0x81, 0x82, 0x85, rng.getrandbits(8))) for _ in range(8))
    t = types[idx]
    lim = bytearray(LIMITS.get(t, LIMITS[rng.choice(list(LIMITS))]))
    if rng.random() < 0.3:
        lim[rng.randrange(5)] ^= 1 << rng.randrange(8)
    sub = rng.choice((0, 1, 2, 3, 3, rng.getrandbits(8)))
    return {0xE550: w(REQ), 0xE552: w(OUT),
            REQ: bytes([sub]) + bytes(lim) + bytes(rng.getrandbits(8) for _ in range(4)),
            OUT: bytes(rng.getrandbits(8) for _ in range(8)),
            0xE548: w(rng.choice((2, 7, 2, 7, rng.getrandbits(16)))),
            0xE661: bytes([rng.getrandbits(8)]),
            0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)),
            0xE65C: bytes([idx]), 0xE65E: bytes(rng.getrandbits(8) for _ in range(2)),
            0xE54C: w(rng.getrandbits(16)),
            TYPES: bytes(types),
            ("linear", 0x614): w(TYPES & 0x3FFF) + w(TYPES >> 14)}


TESTS = [Case("KWP_BL_SID_83_AccessTimingParameters", inputs, returns=(), runs=3000)]
