"""Part of asw/fuel/fuel_flow.c against tq_fcut.a66, which it came from.

Calc_Fcut_Fast: the part-load bits, the conditions met in half the runs,
tco and n_32 on their minimums, the torque request 0 or not. Calc_TQ_St:
the start bit, the start torque map's data (ip_tq_st) and its n_dif_st
axis (two equal breakpoints in the stock calibration) random in half the
runs with n_dif_st on and between the breakpoints, tq_st and the filter
constant random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "749cee5"     # last commit with these in tq_fcut.a66

def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    t, n = rng.getrandbits(8), rng.getrandbits(8)
    v = {ram("tco"): b(t), ram("n_32"): b(n), ram("tqi_req_tra"): w(rng.choice((0, 0, rng.getrandbits(16)))),
         ram("tq_st"): w(rng.getrandbits(16)), ram("n_dif_st"): w(rng.getrandbits(16)),
         "cal": {cal("c_tco_min_fcut_fast"): b(rng.choice((t, t + 1, rng.getrandbits(8)))),
                 cal("c_n_min_fcut_fast"): b(rng.choice((n, n + 1, rng.getrandbits(8)))),
                 cal("c_tq_st_crlc"): b(rng.getrandbits(8))}}
    for k in ("lv_pl", "lv_maf_puls", "lv_lam_fd2c", "lv_ch", "lv_ct", "lv_fcut_fast", "lv_ast"):
        v[ram(k)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        # the start torque map (ip_tq_st, 2x2 words) random: it varies with n_dif_st
        v["cal"][cal("ip_tq_st")] = bytes(rng.getrandbits(8) for _ in range(8))
        # its n_dif_st axis two distinct breakpoints (the stock ones are equal)
        a = rng.getrandbits(16)
        bp = sorted((a, min(a + rng.randint(1, 0x4000), 0xFFFF)))
        v["cal"][cal("ldp_n_dif_st_tq_st")] = w(2) + w(bp[0]) + w(bp[1])
        v[ram("n_dif_st")] = w(rng.choice((bp[0], bp[1], (bp[0] + bp[1]) // 2, rng.getrandbits(16))) - 0x8000)
    if rng.random() < 0.5:
        for k, clr, st in (("lv_maf_puls", 0x8000, 0), ("lv_lam_fd2c", 0x10, 0), ("lv_ch", 0, 0x40), ("lv_ct", 0, 1)):
            v[ram(k)] = w(int.from_bytes(v[ram(k)], "little") & ~clr | st)
        v[ram("tqi_req_tra")] = w(0)
    return v


TESTS = [Case("Calc_Fcut_Fast", inputs, returns=(), runs=3000),
         Case("Calc_TQ_St", inputs, returns=(), runs=3000)]
