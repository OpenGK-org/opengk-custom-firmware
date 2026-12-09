"""BL_Crc_Verify_Step (bsw/boot_crc.c) against the assembly it replaced
(bootloader.a66).

crc_status random, often with one walk's start or under-way bit; each walk's
zone table patched (the same in both images): page 0's boot table (3EECH:
expected CRC, count, start/end pairs; the CRC's start at 3FE6H), the
application's header (0A0010H, the start's pointer at 0A0496H) and the
calibration's (097EE0H, 097EFEH, the start's pointer at 0A04BAH, the
marker at 0A004CH; the starts' pointers at random bytes in RAM, 0C5D0H), each 1-3 zones in the calibration (09xxxxH, the same
in both) or unset (FFH), the expected CRC sometimes the right one; the
cursors at, before or past a zone's end, the zone indexes 0-3 (the
calibration's also random: its table read on past 0C000H, RAM), the CRCs
random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "c17f15f"       # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def l(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def zones(rng):
    n = rng.choice((1, 2, 3))
    out, z = [], 0x90100 + rng.getrandbits(12)
    for _ in range(n):
        size = rng.choice((1, 2, 4, rng.randrange(1, 16)))
        out.append((z, z + size - 1))
        z += size + rng.getrandbits(6)
    return out


def table(rng, zs, acc):
    """expected CRC (the walk's CRC so far or not), count (a byte, then a
    byte), then start/end pairs"""
    if rng.random() < 0.1:
        return b"\xff" * (4 + 8 * 4)
    body = b"".join(l(s) + l(e) for s, e in zs)
    exp = acc if rng.random() < 0.5 else rng.getrandbits(16)
    return w(exp) + bytes([len(zs) if rng.random() < 0.9 else rng.randrange(5), 0]) + body


def cursor(rng, zs, blk):
    s, e = zs[min(blk, len(zs) - 1)]
    return rng.choice((s, e, e + 1, e - 1, s + 1, 0x90000 + rng.getrandbits(16)))   # in the calibration


def inputs(rng):
    st = rng.getrandbits(16)
    if rng.random() < 0.7:
        st = rng.getrandbits(16) & rng.choice((0x1000, 0x0800, 0x0080, 0x0040, 0x0004, 0x0002, 0x1884, 0x0842)) \
            | rng.choice((0x1000, 0x0800, 0x0080, 0x0040, 0x0004, 0x0002, 0))
    bz, ez, cz = zones(rng), zones(rng), zones(rng)
    bb, eb, cb = rng.randrange(4), rng.randrange(4), rng.choice((0, 1, 2, 3, rng.getrandbits(8)))  # past the table: RAM
    ptr = 0xC5D0                                    # the CRCs' starts: random bytes in RAM
    ecu, boot, cal = rng.getrandbits(16), rng.getrandbits(16), rng.getrandbits(16)
    v = {0xE7B6: w(st),
         ("linear", 0x3EEC): table(rng, bz, boot), ("linear", 0x3FE6): w(rng.getrandbits(16)),
         0xA0010: table(rng, ez, ecu), 0xA0496: l(ptr), 0xA04BA: l(ptr + rng.choice((0, 2, 4))),
         ptr: bytes(rng.getrandbits(8) for _ in range(8)),
         0x97EE0: table(rng, cz, cal), 0x97EFE: w(rng.choice((0xFFFF, 0, rng.getrandbits(16)))),
         0xA004C: bytes([rng.choice((0xA8, 0, rng.getrandbits(8)))]),
         0xC17A: w(ecu) + w(boot) + w(cal),
         0xC180: l(cursor(rng, ez, eb)) + l(cursor(rng, bz, bb)) + l(cursor(rng, cz, cb)),
         0xC18F: bytes([bb, eb, cb])}
    return v


TESTS = [Case("BL_Crc_Verify_Step", inputs, returns=(), runs=4000)]
