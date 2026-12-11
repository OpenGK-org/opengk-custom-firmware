"""asw/comm/comm_daq.c against the assembly it replaced (comm_daq.a66).

Each function (far), CCP_DAQ_BuildDTO as it is (ccp_engine_flags bit 11
random: it builds or not). CCP_DAQ_Scheduler and the tasks: the list
0-5, 6 or a random byte (R12's high byte random in some runs; the
cylinder seg_nr also 16 or more), its entry running in most runs, its
last and next ODT small and around each other, kwp_prog_flags bit 8
clear in most, the pending bits 0, one or random; the ODTs at 0E1BCH
with addresses into RAM below 0D800H (random ones reach the register
bank, the stacks or the code flash, which differ between the images).
Advance_Buffer_Ptr(_C966): 0-4 ODTs into the compared RAM.
Flash_Compare_Block: up to four blocks (page offset random, page one of
the calibration's, the images' own, or RAM below 0D800H, away from
the register bank and stacks; length 1-8) from a list in RAM into a buffer.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

ODTS = 0xE1BC       # the ODTs of lists 0-5 (the code flash's table at 4F56H)
REF = "a296e4d"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def odt(rng):
    # an ODT: two bytes, then the seven addresses the DTO's bytes come
    # from, in RAM below 0D800H (not the register bank, the stacks or
    # the code flash, which differ between the images)
    return bytes((rng.getrandbits(8), rng.getrandbits(8))) + \
        b"".join(w(rng.randrange(0xC000, 0xD800)) for _ in range(7))


def entry(rng):
    # the last and next ODT within the list's (0-8): further on, the DTO's
    # pointer reaches the stacks, which differ between the images
    a = rng.randint(0, 8)
    b = min(8, max(0, rng.choice((a, a + 1, a - 1, 0, rng.randint(0, 8)))))
    st = rng.choice((1, 1, 1, 0, rng.getrandbits(8)))
    return bytes((st, a & 0xFF, b)) + bytes(rng.getrandbits(8) for _ in range(5))


def common(rng):
    v = {ram("kwp_prog_flags"): w(rng.getrandbits(16) & ~rng.choice((0x100, 0x100, 0))),
         ram("ccp_engine_flags"): w(rng.getrandbits(16)),
         ram("ccp_daq_pend"): w(rng.choice((0, 1 << rng.randint(0, 15), rng.getrandbits(16)))),
         ram("seg_nr"): bytes([rng.choice((0, 1, 2, 3, 4, 5, 6, 15, 16, 17, rng.getrandbits(8)))])}
    v[0xE50C] = b"".join(entry(rng) for _ in range(6))
    v[ODTS] = b"".join(odt(rng) for _ in range((0xE50C - ODTS) // 16))
    return v


def sched(rng):
    v = common(rng)
    v["R12"] = rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(8))) | \
        (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0)
    return v


def fill(rng):
    return {"R12": 0xE300 + 2 * rng.getrandbits(5), "R13": rng.choice((0, 1, 2, 3, 4)),
            "R14": rng.getrandbits(16)}


def blocks(rng):
    t = b""
    for _ in range(rng.randint(0, 4)):
        pag = rng.choice((0x24, 0x25, 3))
        pof = rng.getrandbits(16)
        if pag == 3:
            pof = rng.randrange(0, 0x17F0) | (pof & 0xC000)
        t += w(pof) + w(pag) + w(rng.randint(1, 8))
    t += w(rng.getrandbits(16)) + w(rng.getrandbits(16)) + w(0)
    return {"R12": 0xE600, "R13": 0xE700, 0xE700: t}


TESTS = [Case("CCP_DAQ_Scheduler", sched, returns=("RL4",), runs=4000, watch=("CCP_DAQ_BUILDDTO",)),
         Case("CCP_DAQ_Task_A", common, returns=(), runs=3000),
         Case("CCP_DAQ_Task_B", common, returns=(), runs=2000),
         Case("CCP_DAQ_Task_C", common, returns=(), runs=2000),
         Case("CCP_DAQ_Task_D", common, returns=(), runs=3000),
         Case("Advance_Buffer_Ptr", fill, returns=(), runs=500),
         Case("Advance_Buffer_Ptr_C966", fill, returns=(), runs=200),
         Case("Flash_Compare_Block", blocks, returns=("R4",), runs=2000)]
