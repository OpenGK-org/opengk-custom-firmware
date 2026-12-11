"""asw/dtc/dtc_activation.c against the assembly it replaced (dtc_activation.a66).

The descriptor one of the calibration's (ids 0-43h at 522EH + 22 id), its
record the one at 0D0DAH + 14 id, random, its status bits 5 and 6 in all
combinations; the test result 0 (passed), a single bit or random; the
freeze-frame counts within the lists (0-5); OBD, the bits to clear and the
ECU's fault word random (the mask often hitting it, the word often 0).
DTC_Update_Status_MIL runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "9b62167"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def common(rng, rec):
    st = (rng.getrandbits(8) & ~0x60) | rng.choice((0, 0x20, 0x40, 0x60))
    v = {rec: b(st) + bytes(rng.getrandbits(8) for _ in range(13)),
         ram("dtc_test_result"): b(rng.choice((0, 0, 1, 2, 4, 6, 8, rng.getrandbits(8)))),
         ram("fmy_f_anz"): b(rng.randint(0, 5)), ram("fmy_s_f_anz"): b(rng.randint(0, 5)),
         ram("obd_sf"): w(rng.getrandbits(16)), ram("trt_word"): w(rng.getrandbits(16)),
         ram("trt_word_hi"): b(rng.getrandbits(8)),
         0xF854: bytes(rng.getrandbits(8) for _ in range(10))}
    if rng.random() < 0.3:
        v[rec + 2] = b(rng.choice((0xFE, 0xFF)))
        v[rec + 0xC] = b(rng.choice((0, 1)))
    return v


def dtc(rng):
    i = rng.choice((rng.randint(0, 0x43), 0, 0x3F, 0x43))
    rec = 0xD0DA + 14 * i
    v = common(rng, rec)
    v.update({"R12": rec, "R13": 0x522E + 22 * i})
    return v


def mil(rng):
    v = common(rng, ram("dtc_st_ecu_mil"))
    m = rng.getrandbits(16)
    sf = rng.choice((0, m & rng.getrandbits(16), rng.getrandbits(16)))
    v.update({"R12": m, ram("ecu_diag_sf_word"): w(sf)})
    return v


TESTS = [Case("DTC_Update_Immediate", dtc, returns=(), runs=6000),
         Case("DTC_Calc_Activation", dtc, returns=(), runs=6000),
         Case("DTC_Calc_Activation_MIL", mil, returns=(), runs=6000)]
