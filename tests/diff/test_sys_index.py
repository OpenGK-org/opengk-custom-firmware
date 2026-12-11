"""asw/sys/sys_index.c against the assembly it replaced (sys_index.a66).

Each function (far). Find_FlashCmd_Index: the table (0A0FA2H, page 28H)
patched in some runs with the id at a random place or absent, the id
random or one of the table's. Resolve_Paged_Addr: the address's page
one of the application's DPPs' or random, the offset random. Write_Far_U32:
a word pair into the compared RAM at segment 0.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402
from layout import ASW_DPP                                     # noqa: E402

REF = "db4dd71"

CMDS = 0xA0FA2


def find(rng):
    i = rng.getrandbits(8)
    v = {"R12": i | (rng.getrandbits(8) << 8 if rng.random() < 0.3 else 0)}
    if rng.random() < 0.7:
        t = [rng.getrandbits(8) for _ in range(6)]
        if rng.random() < 0.8:
            t[rng.randrange(6)] = i
        v[CMDS] = bytes(t)
    return v


def resolve(rng):
    pag = rng.choice(tuple(ASW_DPP) + (rng.getrandbits(10),))
    pof = rng.getrandbits(14)
    return {"R12": (pag & 3) << 14 | pof, "R13": rng.choice((pag >> 2, pag >> 2, rng.getrandbits(16)))}


def store(rng):
    return {"R12": rng.choice((0xE300, 0xF600, 0xD000)) + 2 * rng.getrandbits(6), "R13": 0,
            "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)}


TESTS = [Case("Find_FlashCmd_Index", find, returns=("R4",), runs=3000),
         Case("Resolve_Paged_Addr", resolve, returns=("R4",), runs=3000),
         Case("Write_Far_U32", store, returns=(), runs=500)]
