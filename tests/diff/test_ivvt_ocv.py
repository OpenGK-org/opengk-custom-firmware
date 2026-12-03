"""asw/ivvt/ivvt_ocv.c against the assembly it replaced (ivvt_ocv.a66).

p_ivvt_cam_m at a record at 0E200H (B0H bytes), p_ivvt_cam_s 0CBCAH or
not; IVVT_OCV_Meas_1's parameter record (R12) at 0E300H, pointing at two
cam position bytes (0E310H/0E311H). state_ivvt 2 in most runs (as a word),
the transition state 2-8 or random with the record's +0A8H equal or not,
+0A7H 2 or 3 and +34H 3 in most runs; the position at +14H around the
target minus the hysteresis and around the target difference plus it, the
start position at +0A6H c_cam_dif_min_dly_ivvt away or not, +0A9H, +36H,
+64H-66H 0, 1 or random; in some runs the measurement's end with a
short time. R6 (the caller's, see ivvt_ocv.c) random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with the assembly version

M, REC, POS = 0xE200, 0xE300, 0xE310


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    m = bytearray(rng.getrandbits(8) for _ in range(0xB0))
    c = {}
    tgt, act = rng.getrandbits(8), rng.getrandbits(8)
    hys, dmin = rng.getrandbits(5), rng.getrandbits(6)
    c[cal("c_cam_hys_ad_ivvt")] = b(hys)
    c[cal("c_cam_dif_min_dly_ivvt")] = b(dmin)
    tran = rng.choice((2, 3, 5, 6, 7, 8, rng.getrandbits(16)))
    m[0xA8] = rng.choice((tran & 0xFF, rng.getrandbits(8)))
    m[0xA7] = rng.choice((2, 2, 3, 3, rng.getrandbits(8)))
    m[0x34:0x36] = w(rng.choice((3, 3, 3, rng.getrandbits(16))))
    m[0x36:0x38] = w(rng.choice((1, 0, rng.getrandbits(16))))
    for k in (0x64, 0x65, 0x66, 0xA9):
        m[k] = rng.choice((0, 0, 1, rng.getrandbits(8)))
    d = (tgt - act) & 0xFF if tgt >= act else 0
    m[0x14] = rng.choice(((tgt - hys + rng.randint(-1, 1)) & 0xFF, (d + hys + rng.randint(-1, 1)) & 0xFF,
                          rng.getrandbits(8)))
    m[0xA6] = rng.choice(((m[0x14] + dmin + rng.randint(-1, 1)) & 0xFF,
                          (m[0x14] - dmin + rng.randint(-1, 1)) & 0xFF, rng.getrandbits(8)))
    t = rng.getrandbits(16)
    if rng.random() < 0.3:
        # the measurement's end: started, moved past the minimum, a short time
        m[0xA9] = 1
        m[0xA7] = 3
        m[0x34:0x36] = w(3)
        m[0x64] = m[0x66] = 0
        m[0xA6] = (m[0x14] + dmin + rng.randint(0, 20)) & 0xFF
        m[0x36:0x38] = w(rng.choice((0, 1)))
        m[0xAA:0xAC] = w(t - rng.randint(0, 0x1FF))
        m[0xA8] = tran & 0xFF
    return {M: bytes(m), ram("p_ivvt_cam_m"): w(M),
            ram("p_ivvt_cam_s"): w(rng.choice((0xCBCA, 0xCBCA, 0xCB00, rng.getrandbits(16) & ~1))),
            REC: w(POS) + w(POS + 1), POS: b(tgt) + b(act),
            ram("state_ivvt"): w(rng.choice((2, 2, 2, 1, 0x102, rng.getrandbits(16)))),
            ram("state_ivvt_tran"): w(tran), ram("t_dly_mes_ivvt"): w(t),
            ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt"): b(rng.choice((0, 0, 1))),
            "R12": REC, "R6": rng.getrandbits(16), "cal": c}


P = ("R6", "R7", "R8", "R9")
TESTS = [Case("IVVT_MesStep_d", inputs, returns=(), runs=100),
         Case("IVVT_MesStep_e", inputs, returns=(), runs=100),
         Case("Calc_IVVT_Delay", inputs, returns=(), runs=500),
         Case("IVVT_OCV_Meas_1", inputs, returns=(), preserves=P, runs=8000)]
