"""asw/comm/comm_record.c against the assembly it replaced (comm_record.a66).

The fault memories (0D0D0H, 0CE00H, the index bytes at 0CE8DH) and the
freeze-frame list (0C3DBH) are random RAM, with status nibbles 1, 2, 8 and
others. The DTC indexes stay below 60h: the "table" at 5230H (page 28H) is
code (see diag/diag_by.c), and past that the two images differ, as code
moved. kwp_dtc_mem_sel is 0, 1 or another byte (R13 then comes back).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

BUF = 0xC700


def status(rng):
    return rng.choice((1, 2, 8, 0x11, 0x28, 0x38, rng.getrandbits(8)))


def records(rng):
    v = {ram("kwp_dtc_mem_sel"): bytes([rng.choice((0, 0, 1, 1, 2, rng.getrandbits(8)))])}
    i = rng.choice((rng.randrange(0, 12), rng.randrange(0, 0x60)))
    k = rng.randrange(0, 0x60)
    for base in (0xD0D0, 0xCE00):
        a = base + 14 * i
        if a < 0xE000:
            v[a] = bytes([status(rng)])
            v[a + 0x0D] = bytes([status(rng)])
    if 0xCE8D + 2 * i < 0xE000:
        v[0xCE8D + 2 * i] = bytes([k])
    if 0xC3DB + i < 0xCE00:
        v[0xC3DB + i] = bytes([rng.randrange(0, 0x60)])
    v["R12"] = (rng.getrandbits(8) << 8) | i
    v["R13"] = rng.getrandbits(16)
    return v


def shift(rng):
    n = rng.choice((0, 1, 2, rng.randrange(0, 20), rng.getrandbits(8)))
    f = rng.choice((0, n - 1 & 0xFF, rng.randrange(0, 20), 0xFF, rng.getrandbits(8)))
    return {BUF - 1: rng.randbytes(0x110), "R12": BUF,
            "R13": rng.getrandbits(8) << 8 | n, "R14": rng.getrandbits(8) << 8 | f}


TESTS = [
    Case("Get_DTC_Record_1", records, returns=("R4",), runs=3000),
    Case("Get_DTC_Record_2", records, returns=("R4",), runs=3000),
    Case("Read_FreezeFrame_2", records, returns=("R4",), runs=2000),
    Case("Delay_Loop_da664", shift, returns=(), runs=2000),
    Case("Nop_da69e", lambda rng: {}, returns=(), runs=10),
]
