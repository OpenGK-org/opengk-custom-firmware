"""asw/comm/comm_ccp_region.c against the assembly it replaced (cp_crc16.a66).

CCP_Find_Region (the download region lookup): addresses at, one before
and one after each region's start and end (from the firmware's own tables
in page 28H, the same in both images), lengths that end inside, at the end
or past it, both tables. Calc_CRC16_Flash: random bytes in RAM (linear
0C000H...) or the calibration, which is the same in both images (code is
not: the C moves it), lengths 0 to 64.
"""
import os
import struct

from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
FLASH = open(os.path.join(REPO, "build", "out", "opengk01.bin"), "rb").read()  # at 80000H
LV_CP_ACT = 0xFD3A


def regions(a, n):
    return [struct.unpack_from("<LLBB", FLASH, a - 0x80000 + 10 * i) for i in range(n)]


TABLES = {0: regions(0xA4D1A, 6), 1: regions(0xA4CF2, 4)}


def lookup(rng):
    sel = rng.choice((0, 1)) if rng.random() < 0.9 else rng.getrandbits(16)
    tab = TABLES[1 if sel else 0]
    start, end, _, _ = rng.choice(tab)
    r = rng.random()
    if r < 0.4:
        addr = start + rng.randint(-1, 1)
    elif r < 0.7:
        addr = end + rng.randint(-1, 1)
    elif r < 0.9:
        addr = rng.randint(min(start, end), max(start, end))
    else:
        addr = rng.getrandbits(32)
    addr &= 0xFFFFFFFF
    room = (end - addr + 1) & 0xFFFF
    ln = rng.choice((room, room + 1, max(room - 1, 0), 1, 0, rng.getrandbits(16))) & 0xFFFF
    return {"R12": addr & 0xFFFF, "R13": addr >> 16, "R14": ln, "R15": sel,
            LV_CP_ACT: rng.getrandbits(16)}


def crc(rng):
    ln = rng.randint(0, 64)
    if rng.random() < 0.7:
        a = rng.randrange(0xC000, 0xD800 - ln)
    else:
        a = rng.randrange(0x90000, 0xA0000 - ln)
    return {"R12": a & 0xFFFF, "R13": a >> 16, "R14": ln}


TESTS = [
    Case("CCP_Find_Region", lookup, returns=("RL4",), runs=3000),
    Case("Calc_CRC16_Flash", crc, returns=("R4",), runs=1500),
]
