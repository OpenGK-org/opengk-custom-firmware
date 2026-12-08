"""bsw/boot_session.c against the assembly it replaced (bootloader.a66).

Timer 1's registers random before its set-up (compared by name after). The
programming state 2 or random. The routine check: the session state's bits
random, the three arguments' low bytes equal or not under random high bytes.
The permission table in RAM (page 3, 0C300H) or in page 0 (0300H, random
bytes over the jump tables there for the call), the session index random (the offset wraps within the
page), the unlocked levels random; R12/R13 kept. The copy: 8 random bytes
from 0C500H to 0C400H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "95f2f28"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def timer(rng):
    return {"T01CON": rng.getrandbits(16), "T1REL": rng.getrandbits(16), "T1IC": rng.getrandbits(8)}


def state(rng):
    return {0xE7C1: bytes([rng.choice((1, 2, 2, rng.getrandbits(8)))]), 0xE7C4: bytes([rng.getrandbits(8)])}


def routine(rng):
    lo = rng.getrandbits(8)
    same = lambda: lo if rng.random() < 0.6 else rng.getrandbits(8)      # noqa: E731
    return {0xE660: bytes([rng.choice((2, 4, 6, 0, 1, rng.getrandbits(8)))]),
            "R12": rng.getrandbits(8) << 8 | lo, "R13": rng.getrandbits(8) << 8 | same(),
            "R14": rng.getrandbits(8) << 8 | same()}


def permission(rng):
    idx = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
    v = {0xE65C: bytes([idx]), 0xE65D: bytes([rng.choice((1, 3, 5, 7, rng.getrandbits(8)))])}
    if rng.random() < 0.5:
        off, page = 0xC300, 3
        v[0xC300] = bytes(rng.getrandbits(8) for _ in range(0x100))
    else:                           # page 0's jump tables there differ between the images:
        off, page = 0x0300, 0       # both get the same bytes for the call
        v[("linear", 0x0300)] = bytes(rng.getrandbits(8) for _ in range(0x100))
    v["R12"] = (off & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))
    v["R13"] = page
    return v


def copy(rng):
    return {0xC500: bytes(rng.getrandbits(8) for _ in range(8)), "R12": 0xC400, "R13": 0xC500}


TESTS = [Case("BL_Timer1_Init", timer, returns=("T01CON", "T1REL", "T1IC"), near=True, runs=200),
         Case("BL_EnterProgrammingSession", state, returns=(), runs=100),
         Case("BL_Transfer_Finalize", state, returns=("RL4",), near=True, runs=300),
         Case("BL_CheckRoutinePreconditions", routine, returns=("RL4",), runs=1500),
         Case("KWP_Check_ServicePermission", permission, returns=(), preserves=("R12", "R13"), runs=2000),
         Case("BL_RamMirror_Copy8", copy, returns=(), near=True, runs=200)]
