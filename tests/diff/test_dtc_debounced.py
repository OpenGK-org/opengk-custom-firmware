"""asw/dtc/dtc_debounced.c against the assembly it replaced (dtc_debounced.a66).

The descriptor one of the calibration's (ids 0-43h, 58h for the MIL
exception's id), its record the one at 0D0DAH + 14 id, random: the status
bits 5/6 in all combinations, the debounce counter 0, 1, around the
maximum or random, the flags' cycle bits, the readiness and trip counters
around their limits; the increment and maximum 0, small or random; the
test result 0, a single bit or random; the fault lists' counts 0-5. The
freeze frame and the readiness routine run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "6f2376f"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def rec_inputs(rng):
    i = rng.choice((rng.randint(0, 0x43), 0x58, 0x47, 0))
    rec = 0xD0DA + 14 * i
    mx = rng.choice((0, 1, 5, 20, rng.getrandbits(8)))
    inc = rng.choice((0, 1, 2, 7, rng.getrandbits(8)))
    st = (rng.getrandbits(8) & ~0x60) | rng.choice((0, 0x20, 0x40, 0x60))
    r = bytearray(rng.getrandbits(8) for _ in range(14))
    r[0] = rng.choice((st, st, 0))
    r[1] = rng.choice((0, 0, 1, mx, mx - 1, mx + 1, rng.getrandbits(8))) & 0xFF
    r[2] = rng.choice((0xFE, 0xFF, rng.getrandbits(8)))
    r[0x0A] = rng.getrandbits(8) & ~rng.choice((0, 0x30, 0x20, 0x10))
    r[0x0B] = rng.choice((mx, mx - 1, 0, rng.getrandbits(8))) & 0xFF
    r[0x0C] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
    v = {"R12": rec, "R13": 0x522E + 22 * i,
         "R14": inc | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0),
         "R15": mx | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0),
         rec: bytes(r),
         ram("dtc_test_result"): b(rng.choice((0, 0, 1, 2, 4, 6, 8, rng.getrandbits(8)))),
         ram("fmy_f_anz"): b(rng.randint(0, 5)), ram("fmy_s_f_anz"): b(rng.randint(0, 5)),
         ram("obd_sf"): w(rng.getrandbits(16)), ram("lv_ast"): w(rng.getrandbits(16)),
         ram("lv_conf_mis"): w(rng.getrandbits(16)), ram("trt_word"): w(rng.getrandbits(16)),
         ram("trt_word_hi"): b(rng.getrandbits(8)), 0xF854: bytes(rng.getrandbits(8) for _ in range(10))}
    return v


TESTS = [Case("DTC_Update_Debounced", rec_inputs, returns=(), runs=8000),
         Case("DTC_Update_Debounced_OBD", rec_inputs, returns=(), runs=6000),
         Case("DTC_Update_Imm_V2", rec_inputs, returns=(), runs=4000),
         Case("DTC_Update_Status_MIL", rec_inputs, returns=(), runs=4000),
         Case("DTC_Debounce_Core", rec_inputs, returns=(), runs=3000)]
