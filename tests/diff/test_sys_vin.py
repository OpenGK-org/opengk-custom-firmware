"""asw/sys/sys_vin.c against the assembly it was split from (sys_programmed.a66).

Is_Block_Erased: 17 bytes at a page and offset (page 3: RAM at 0E300H,
the offset's top bits random) all FFH in most runs, one byte not in some;
USR0 compared. Check_VIN_Programmed: the VIN block in page 0 (3E1DH,
erased in the image) patched erased or not. KWP_SID3B_WriteBlock90:
kwp_lid90_idx 0-4 or random, the source in RAM; USR0 compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "9f245cb"


def block(rng):
    d = bytearray(b"\xff" * 0x12)
    if rng.random() < 0.4:
        d[rng.randrange(0x12)] = rng.getrandbits(8)
    return bytes(d)


def b(x):
    return bytes([x & 0xFF])


def erased(rng):
    return {"R12": 0x2300 | rng.choice((0, 0x4000, 0xC000)), "R13": 3, 0xE300: block(rng)}


def vin(rng):
    return {("linear", 0x3E1D): block(rng), ram("kwp_lid90_idx"): b(rng.getrandbits(8)),
            0xD72E: bytes(rng.getrandbits(8) for _ in range(0x12))}


def write(rng):
    return {"R12": 0xE300, 0xE300: bytes(rng.getrandbits(8) for _ in range(0x12)),
            ram("kwp_lid90_idx"): b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))),
            0xD72E: bytes(rng.getrandbits(8) for _ in range(0x12))}


TESTS = [Case("Is_Block_Erased", erased, returns=("USR0",), runs=2000),
         Case("Check_VIN_Programmed", vin, returns=(), runs=1000),
         Case("KWP_SID3B_WriteBlock90", write, returns=("USR0",), runs=1000)]
