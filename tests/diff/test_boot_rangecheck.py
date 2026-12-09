"""BL_Check_Address_Range_Access (bsw/boot_kwp_mem.c) and
BL_Flash_ClassifyOpAddrRange (bsw/boot_flash.c) against the assembly they
replaced (bootloader.a66).

The range check: the memory request at 0E7C8H (page 3, as the services
pass it): its pointer into a request at 0C600H (the address's bytes,
random), the length 0, 1, small or random, the width 0-4 or random, the
security byte's and the NRC's pointers at RAM (0C5F8H, 0E661H); the limit
on the stack's place in RAM (0C5E0H, page 3): a region table in RAM
(0C400H, 1-5 records of start, end and flags, contiguous or not, the
addresses near the address's) and its count (sometimes past the table).
The classification: the download's start (bank word with the counter's
byte, offset) near each boundary or random, the size 1, small, crossing
or random, or one that wraps (32 bits) to an end in bank 9 or the
signatures.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "3c77005"       # last commit with the assembly version

TBL, LIM, REQ, SEC = 0xC400, 0xC5E0, 0xC600, 0xC5F8


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def l(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def check(rng):
    width = rng.choice((1, 2, 3, 3, 3, 4, 0, rng.getrandbits(8) & 7))
    addr = rng.choice((rng.getrandbits(21), rng.getrandbits(32), 0x90000 + rng.getrandbits(16),
                       0xC000 + rng.getrandbits(12)))
    req = (addr & 0xFFFFFFFF).to_bytes(4, "big")[-width:] if width and width <= 4 else \
        bytes(rng.getrandbits(8) for _ in range(width))
    a = int.from_bytes(req[-4:], "big") & 0x1FFFFF if req else 0
    length = rng.choice((0, 1, 2, 16, 0x100, rng.getrandbits(16), rng.getrandbits(32)))
    recs = bytearray()
    start = max(0, a - rng.choice((0, 1, 0x10, 0x100, rng.getrandbits(12))))
    n = rng.randrange(1, 6)
    for _ in range(n):
        size = rng.choice((1, 0x10, 0x100, 0x1000, rng.getrandbits(16)))
        end = start + size - 1
        recs += l(start) + l(end) + bytes([rng.choice((0xFF, 0x02, 0x04, 0, rng.getrandbits(8))), 0])
        start = end + 1 if rng.random() < 0.7 else end + rng.choice((2, 0x10))
    recs += bytes(rng.getrandbits(8) for _ in range(20))
    count = rng.choice((n, n, 1, n + 1, rng.getrandbits(8)))
    return {0xE7C8: w(REQ) + l(length) + l(rng.getrandbits(32)) + bytes([width, 0]) + w(SEC) + w(0xE661),
            REQ: req + bytes(rng.getrandbits(8) for _ in range(8)),
            SEC: bytes([rng.choice((0xFF, 2, 4, 6, 0, rng.getrandbits(8)))]),
            0xE661: bytes([rng.getrandbits(8)]),
            TBL: bytes(recs),
            LIM: w(TBL & 0x3FFF) + w(TBL >> 14) + bytes([count, 0]),
            "R12": 0xE7C8 & 0x3FFF, "R13": 3, "R14": LIM & 0x3FFF, "R15": 3}


def classify(rng):
    start = rng.choice((0x9FFEF, 0x9FFF0, 0x9FFFF, 0xA0000, 0xA000F, 0xA0010, 0x90000, 0x8FFFF,
                        0xFFFFF, 0x100000, 0x3DFF, 0x3E00, 0x3FFF, 0x4000,
                        0x90000 + rng.getrandbits(16), 0xA0000 + rng.getrandbits(18), rng.getrandbits(24)))
    if rng.random() < 0.2:
        start |= rng.getrandbits(8) << 24           # the block counter's byte
    size = rng.choice((1, 2, 0x10, 0x11, 0x100, 0x10000, rng.getrandbits(16), rng.getrandbits(32), 0))
    if rng.random() < 0.25:                         # a size that wraps: the end below the start
        start = 0xA0010 + rng.getrandbits(16)
        end = rng.choice((0x90000 + rng.getrandbits(16), 0x9FFF0 + rng.getrandbits(4),
                          0xA0000 + rng.getrandbits(4), rng.getrandbits(20)))
        size = (end - start + 1) & 0xFFFFFFFF
    return {0xE7AE: l(start) + l(size), 0xC18D: bytes([rng.getrandbits(8)])}


TESTS = [Case("BL_Check_Address_Range_Access", check, returns=(), runs=4000),
         Case("BL_Flash_ClassifyOpAddrRange", classify, returns=("RL4",), runs=3000, near=True)]
