"""asw/ivvt/ivvt_dtc.c against the assembly it was split from (ivvt_elec.a66).

p_ivvt_cam_m at a record at 0E200H whose +08H/+0AH point at two equal or
different words (0E400H/0E402H), +0E2H/+0E7H/+21H 0 or not, the position
at +14H/+17H around the target and band; Diag_DTC_dd610's record (R12) at
0E300H pointing at two position bytes (0E310H/0E311H). The battery on its
limit, state_ivvt 1, 2, 4 or random (as a word), the two checks'
debounce increments and limits 0, 1 or random, the CAN group bits and
the inhibit bits random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with these in ivvt_elec.a66

M, REC, POS, OUT = 0xE200, 0xE300, 0xE310, 0xE400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    m = bytearray(rng.getrandbits(8) for _ in range(0xF0))
    tgt, act = rng.getrandbits(8), rng.getrandbits(8)
    hm, hr = rng.getrandbits(5), rng.getrandbits(5)
    m[0x08:0x0A] = w(OUT)
    m[0x0A:0x0C] = w(OUT + 2)
    for k in (0x21, 0xE2, 0xE7):
        m[k] = rng.choice((0, 0, 1, rng.getrandbits(8)))
    lo = max(tgt - act - hm, 0) & 0xFF
    m[0x14] = rng.choice(((lo + rng.randint(-1, 1)) & 0xFF, (tgt + hm + rng.randint(-1, 1)) & 0xFF,
                          rng.getrandbits(8)))
    m[0x17] = rng.choice(((tgt + hr + rng.randint(-1, 1)) & 0xFF, (tgt - hr + rng.randint(-1, 1)) & 0xFF,
                          rng.getrandbits(8)))
    o = rng.getrandbits(16)
    vb = rng.getrandbits(8)
    v = {M: bytes(m), ram("p_ivvt_cam_m"): w(M), REC: w(POS) + w(POS + 1), POS: b(tgt) + b(act),
         OUT: w(o) + w(rng.choice((o, o ^ 1, rng.getrandbits(16)))), "R12": REC,
         ram("vb"): b(vb), ram("state_ivvt"): w(rng.choice((1, 2, 2, 4, 0x102, rng.getrandbits(16)))),
         "cal": {cal("c_vb_diag_ivvt"): b(rng.choice((vb, vb + 1, 0))), cal("c_cam_hys_diag_mec_ivvt"): b(hm),
                 cal("c_cam_hys_ref_ivvt"): b(hr),
                 # the two checks' debounce (the tooth-offset increment is 0 in the
                 # stock calibration, which makes its result irrelevant)
                 cal("c_abc_inc_tooth_off_ivvt"): b(rng.choice((0, 1, rng.getrandbits(8)))),
                 cal("c_abc_max_tooth_off_ivvt"): b(rng.choice((1, 10, rng.getrandbits(8)))),
                 cal("c_abc_inc_ad_mec_ref_ivvt"): b(rng.choice((0, 1, rng.getrandbits(8)))),
                 cal("c_abc_max_ad_mec_ref_ivvt"): b(rng.choice((1, 10, rng.getrandbits(8))))}}
    for k in ("lv_diag_trip_avl_ivvt", "lv_cam_ad_di_ivvt", "dtc_st_grp_can"):
        v[ram(k)] = w(rng.getrandbits(16) & rng.choice((0xFFFF, ~0x12 & 0xFFFF)))
    return v


TESTS = [Case("Set_cam_dif_int_save_ivvt_in_1_07e", inputs, returns=(), runs=100),
         Case("Diag_IVVT_Elec_SetDTC", inputs, returns=(), runs=3000),
         Case("Diag_DTC_dd610", inputs, returns=(), runs=5000)]
