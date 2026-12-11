"""asw/dtc/dtc_adaptive.c against the assembly it replaced (dtc_adaptive.a66).

Count_DTC_By_Status_2 gets codes from the image's DTC table (5230H in
page 28H, 66h entries of 22 bytes: +0/+2/+4) or random ones;
DTC_Status_Tick a record in RAM; Read_FreezeFrame_1 an index 0-4 into the
freeze-frame list at 0C3DBH (as its callers, below fmy_f_anz; past the
list the bytes are random RAM and index past the DTC table, into data with
pointers to code that moves), with the records at 0D0D0H random.
Reset_Adaptive_LearnedValues runs every entry's reset handler on random
RAM, with lv_ecu_stat 0, the cp ring index 0-15, the freeze-frame count 0-5
and crc_status 0 (see test_sw_pump_2, test_hi_req).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "0043b56"     # last commit with the assembly version

_IMG = open(os.path.join(os.path.dirname(__file__), "..", "..", "build", "out", "opengk01.bin"), "rb").read()
CODES = sorted({int.from_bytes(_IMG[0x21230 + 22 * k + o:0x21232 + 22 * k + o], "little")
                for k in range(0x66) for o in (0, 2, 4)})
REC = 0xD600


def inputs(rng):
    return {"R12": rng.choice((rng.choice(CODES), rng.choice(CODES), rng.getrandbits(16), 0)),
            ram("lv_ecu_stat"): 0, ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]),
            ram("fmy_f_anz"): bytes([rng.randrange(6)]), ram("crc_status"): 0}


def ff(rng):
    v = inputs(rng)
    v["R12"] = rng.randrange(5) | rng.getrandbits(8) << 8
    return v


def tick(rng):
    return {REC: bytes([rng.getrandbits(8), rng.getrandbits(8)]), "R12": REC}


TESTS = [Case("Count_DTC_By_Status_2", inputs, returns=("RL4",), runs=2000),
         Case("DTC_Status_Tick", tick, returns=(), runs=500),
         Case("Read_FreezeFrame_1", ff, returns=("R4",), runs=2000),
         Case("Reset_Adaptive_LearnedValues", inputs, returns=("RL4",), runs=200,
              max_instructions=2_000_000)]
