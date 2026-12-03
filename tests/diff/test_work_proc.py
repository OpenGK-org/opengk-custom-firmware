"""asw/work/work_proc.c against the assembly it replaced (work_proc.a66).

The DTC one of the grouped ones (47h-4Ah: groups 0-3, 24h and 17h: 4-5)
or another; its record and the four lists' entries random (the counters
0-3 mostly, the flags' pending/done bits in all combinations); OBD on in
most runs; the misfire counters around their thresholds.
DTC_Process_StatusByte and OBD_Readiness_Grp2 run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d05f47c"     # last commit with the assembly version

IDS = (0x47, 0x48, 0x49, 0x4A, 0x24, 0x17)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def entries(rng, n):
    out = bytearray()
    for _ in range(n):
        e = bytearray(rng.getrandbits(8) for _ in range(8))
        e[4] = rng.getrandbits(8) & ~rng.choice((0, 0x10, 0x50, 0x70))
        e[5] = rng.choice((0, 1, 2, 3, 3, rng.getrandbits(8)))
        out += e
    return bytes(out)


def inputs(rng):
    i = rng.choice(IDS) if rng.random() < 0.85 else rng.randint(0, 0x4F)
    rec = 0xD0DA + 14 * i
    v = {"R12": i | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0),
         rec: bytes(rng.getrandbits(8) for _ in range(14)),
         0xD69A: entries(rng, 4), 0xD6BA: entries(rng, 4), 0xD6DA: entries(rng, 4), 0xD6FA: entries(rng, 2),
         ram("obd_sf"): w(rng.getrandbits(16) | (0x2000 if rng.random() < 0.85 else 0)),
         ram("lv_er_carb_b4"): w(rng.getrandbits(16)),
         ram("mis_a_obd_ctr"): b(rng.choice((2, 3, rng.getrandbits(8)))),
         ram("mis_b4_obd_ctr"): b(rng.choice((3, 4, rng.getrandbits(8))))}
    v[rec + 2] = b(rng.choice((0, 1, 2, 3, rng.getrandbits(8))))
    return v


TESTS = [Case("DTC_Status_Proc_1", inputs, returns=(), runs=5000),
         Case("DTC_Status_Proc_2", inputs, returns=(), runs=4000),
         Case("DTC_Status_Proc_3", inputs, returns=(), runs=4000),
         Case("Eval_DTC_Status", inputs, returns=(), runs=2000),
         Case("Calc_Mis_Rate_FromFault", inputs, returns=("USR0",), runs=2000)]
