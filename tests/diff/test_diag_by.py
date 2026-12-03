"""asw/diag/diag_by.c against the assembly it replaced (diag_by.a66).

The DTC list at CE8DH filled with 0 to 10 entries (indices small: the
"DTC table" at 0A5230H is sys_output's code, see diag_by.c, placed at the
same address in both images), random records; the code looked for present (first, middle,
last entry) or absent; for the count, a code taken from the DTC table of
one of the entries, or random.
"""
import os
import struct

from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

HERE = os.path.dirname(os.path.abspath(__file__))
FLASH = open(os.path.join(os.path.dirname(os.path.dirname(HERE)), "build", "out", "opengk01.bin"), "rb").read()
LIST, RECS, STORED = 0xCE8D, 0xCE00, 0xC35F


def dtc_codes(idx):
    a = 0xA5230 + 0x16 * idx - 0x80000
    return struct.unpack_from("<3H", FLASH, a)


def state(rng):
    n = rng.randint(0, 10)
    idx = [rng.randrange(0, 0x60) for _ in range(n)] + [0xFF] * (11 - n)
    pairs = bytes(b for i in idx for b in (i, rng.getrandbits(8)))
    recs = bytes(rng.getrandbits(8) for _ in range(14 * 11))
    # the records (0CE00H..0CE99H) overlap the list (0CE8DH): the list goes
    # in last, so the indices the function reads are the ones drawn above
    return idx, n, {RECS: recs, LIST: pairs, STORED: bytes([rng.getrandbits(8)])}


def find(rng):
    idx, n, v = state(rng)
    v["R12"] = (rng.getrandbits(8) << 8) | (rng.choice(idx[:n]) if n and rng.random() < 0.7 else rng.getrandbits(8))
    return v


def count(rng):
    idx, n, v = state(rng)
    if rng.random() < 0.7:
        v["R12"] = rng.choice(dtc_codes(rng.choice(idx[:max(n, 1)]) if n else 0))
    else:
        v["R12"] = rng.getrandbits(16)
    return v


TESTS = [
    Case("Find_DTC_By_Status", find, returns=(), runs=2000),
    Case("Count_DTC_By_Status", count, returns=("RL4",), runs=2000),
]
