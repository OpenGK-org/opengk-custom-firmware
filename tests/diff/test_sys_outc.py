"""asw/sys/sys_output.c's functions without ESFR writes against sys_output.a66.

Reset_CC13IC_27e and Init_CC5_Output: the SFRs they set (CC13IC, CCM3,
CC5, CC5IC, CCM1) random before and compared after. Diag_Output_Stage:
sched_flags2 and ssc_req random. Store_With_Check and Compare_Buffers_Eq: the
word and its check value in RAM, equal (with the offset 6393H) in some
runs; USR0 compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "93b1edd"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def sfrs(rng):
    v = {n: rng.getrandbits(16) for n in ("CC13IC", "CCM3", "CC5", "CC5IC", "CCM1")}
    v.update({ram("vs2_rd"): bytes([rng.getrandbits(8)]), ram("vs2_wr"): bytes([rng.getrandbits(8)]),
              0xF60C: bytes(rng.getrandbits(8) for _ in range(8))})
    return v


def flags(rng):
    return {ram("sched_flags2"): w(rng.getrandbits(16)), ram("ssc_req"): w(rng.getrandbits(16))}


def pair(rng):
    a = rng.getrandbits(16)
    c = rng.choice(((a - 0x6393) & 0xFFFF, rng.getrandbits(16)))
    return {"R12": 0xE300, "R13": 0xE302, "R14": rng.getrandbits(16), 0xE300: w(a) + w(c)}


TESTS = [Case("Reset_CC13IC_27e", sfrs, returns=("CC13IC", "CCM3"), runs=200),
         Case("Init_CC5_Output", sfrs, returns=("CC5", "CC5IC", "CCM1"), runs=200),
         Case("Diag_Output_Stage", flags, returns=(), runs=1000),
         Case("Store_With_Check", pair, returns=(), runs=300),
         Case("Compare_Buffers_Eq", pair, returns=("USR0",), runs=1000)]
