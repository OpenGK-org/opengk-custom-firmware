"""asw/vs/vs_seq.c against the assembly it replaced (vs_seq.a66).

Diag_TPS_Det with the step (lv_cyl_f4af) 0-4, 5 or random, so each task
and the wrap; the coolant raw value, sum and count random. The temperature
task with tco and vs on their limits, tco on 9Fh and on tco_st + 1Ch, the
throttle-detection, warm-up and idle bits random. The arms alone aren't
called: in the assembly they end in the dispatcher's tail.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677a400"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    t, s, vs = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)
    v = {ram("lv_cyl_f4af"): b(rng.choice((0, 0, 0, 1, 2, 3, 4, 5, rng.getrandbits(8)))),
         ram("tco"): b(rng.choice((t, 0x9F, 0xA0, (s + 0x1C) & 0xFF, (s + 0x1D) & 0xFF))),
         ram("tco_st"): b(s), ram("vs"): b(vs),
         "cal": {cal("c_tco_min_fl"): b(rng.choice((t, t + 1, rng.getrandbits(8)))),
                 cal("c_vs_min_fl"): b(rng.choice((vs, vs + 1, rng.getrandbits(8))))}}
    for n in ("lv_err_tps_det", "lv_pl", "obd_sf", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Diag_TPS_Det", inputs, returns=(), runs=6000)]
