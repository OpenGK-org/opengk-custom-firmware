"""asw/work/work_readiness.c against the assembly it replaced (work_readiness.a66).

The fault list (0C3DBH) holds 0-5 DTC ids, mostly the grouped ones
(47h-4Ah: groups 0-3, 24h/17h: 4-5) and 43h, else others below 44h; their
entries (0D0D0H + 14 id) and the four group lists random with the flag
bits (6, 5, 4, 3, 2, 1) in all combinations, the counters 0-3 and the
timers 0, 1 or random; the band (0D672H, 4 bytes) equal to an entry's in
half the runs; obd_sf, crc_status, mis_b4_obd_ctr_save (0-5) random. The routines
called run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f5e136d"     # last commit with the assembly version

IDS = (0x47, 0x48, 0x49, 0x4A, 0x24, 0x17, 0x43)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng):
    f = rng.getrandbits(8)
    if rng.random() < 0.6:
        f = (f | 0x60) & ~0x10
    return f


def entries(rng, n):
    out = bytearray()
    for _ in range(n):
        e = bytearray(rng.getrandbits(8) for _ in range(8))
        e[4] = flags(rng)
        e[5] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
        e[6] = rng.choice((0, 1, 1, 2, rng.getrandbits(8)))
        out += e
    return bytes(out)


def inputs(rng):
    n = rng.randint(0, 5)
    ids = [rng.choice(IDS) if rng.random() < 0.8 else rng.randint(0, 0x43) for _ in range(n)]
    v = {ram("fmy_f_anz"): b(n), 0xC3DB: bytes(ids + [0] * (5 - n)),
         0xD69A: entries(rng, 4), 0xD6BA: entries(rng, 4), 0xD6DA: entries(rng, 4), 0xD6FA: entries(rng, 2),
         ram("obd_sf"): w(rng.getrandbits(16)), ram("crc_status"): w(rng.getrandbits(16) & rng.getrandbits(16)),
         ram("mis_b4_obd_ctr_save"): b(rng.randint(0, 5))}
    for i in set(ids):
        r = bytearray(rng.getrandbits(8) for _ in range(14))
        r[0x0A] = flags(rng)
        r[0x0C] = rng.choice((0, 1, 2, rng.getrandbits(8)))
        v[0xD0D0 + 14 * i] = bytes(r)
    if rng.random() < 0.5:
        # the band: the first entry's bytes of a random list
        lst = rng.choice((0xD69A, 0xD6BA, 0xD6DA, 0xD6FA))
        v[0xD672] = v[lst][:4]
    return v


TESTS = [Case("OBD_Readiness_DTC", inputs, returns=(), runs=8000),
         Case("OBD_Readiness_Grp4", inputs, returns=(), runs=300)]
