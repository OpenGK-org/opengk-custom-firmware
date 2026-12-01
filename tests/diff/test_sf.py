"""asw/sf.c against the assembly it replaced (sf.a66).

The records are two 7-byte RAM buffers (sometimes the same one), with
bytes near each other so that the windows cross, contain each other and
sit within 17H. Sort3_Bytes returns in USR0. Get_Diag_Status_Bits reads
the (random) bitmaps at 0F854H, 0D70AH, 0F862H and 0F870H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "890d876"     # last commit with the assembly version

A, B = 0xD600, 0xD610


def rec(rng, base=None):
    if base is None or rng.random() < 0.3:
        return bytes(rng.getrandbits(8) for _ in range(7))
    return bytes(max(0, min(255, x + rng.randrange(-30, 31))) if rng.random() < 0.8 else x for x in base)


def records(rng):
    a = rec(rng)
    b = rec(rng, a)
    v = {A: a, B: b}
    if rng.random() < 0.15:
        v["R12"], v["R13"] = A, A
    else:
        v["R12"], v["R13"] = (A, B) if rng.random() < 0.5 else (B, A)
    v[ram("obd_sf")] = rng.getrandbits(16).to_bytes(2, "little")
    return v


def index(rng):
    return {"R12": rng.getrandbits(16)}


TESTS = [
    Case("Sort3_Bytes", records, returns=("USR0",), runs=3000),
    Case("DTC_Process_StatusByte", records, returns=(), runs=5000),
    Case("Get_Diag_Status_Bits", index, returns=("RL4",), runs=3000),
]
