"""Part of asw/tia.c against tia.a66's Acq_TIA_Mes, which it came from.

The air temperature curve constant in most runs, so tia_mes is known: on
the range limits, around tia by the gradient limit, or random. The
condition words random (each bit half the time), the session and
scheduler bits set in most runs, the plausibility timers 0, 1 or random,
tco - tco_st on its threshold, t_ast and t_is on theirs, vs on both speed
limits, the counter t_vs_tia_plaus 0, 1, 2 or random, tia's spread on the
plausibility thresholds.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with Acq_TIA_Mes in assembly


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pick(rng, *xs):
    return rng.choice(xs + (rng.getrandbits(8),))


def inputs(rng):
    c = {}
    tia = rng.getrandbits(8)
    lo, hi = rng.getrandbits(8), rng.getrandbits(8)
    g = rng.getrandbits(5)
    m = rng.choice((lo, lo - 1, hi, hi + 1, tia + g, tia + g + 1, tia - g, tia - g - 1, rng.getrandbits(8))) & 0xFF
    c[cal("c_tia_min_diag")] = b(lo)
    c[cal("c_tia_max_diag")] = b(hi)
    c[cal("c_tia_grd_max_diag")] = b(g)
    if rng.random() < 0.85:
        c[cal("ip_tia__vtia")] = bytes([m] * 16)
    tco, tco_st = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_tco_dif_tia_plaus")] = b(rng.choice(((tco - tco_st + 0x40) & 0xFF, (tco - tco_st + 0x3F) & 0xFF,
                                                  rng.getrandbits(8))))
    c[cal("c_tco_diag")] = b(rng.choice((tco, tco + 1, rng.getrandbits(8))))
    c[cal("c_tco_tia_plaus")] = b(rng.choice((tco, tco - 1, rng.getrandbits(8))))
    vs = rng.getrandbits(8)
    c[cal("c_vs_min_tia_plaus")] = b(rng.choice((vs, vs - 1, rng.getrandbits(8))))
    c[cal("c_vs_tia_plaus")] = b(rng.choice((vs, vs + 1, rng.getrandbits(8))))
    tast = rng.getrandbits(16)
    c[cal("c_t_tia_plaus")] = w(rng.choice((tast, tast - 1, rng.getrandbits(16))))
    st = rng.getrandbits(8)
    c[cal("c_tia_plaus_diag")] = b(rng.choice((abs(tia - st), abs(tia - st) + 1, rng.getrandbits(8))))
    for k in ("c_abc_inc_tia_plaus_diag", "c_abc_max_tia_plaus_diag"):
        c[cal(k)] = b(pick(rng, 0, 1, 2, 0xFF))
    v = {ram("tia"): b(tia), ram("tco"): b(tco), ram("tco_st"): b(tco_st), ram("vs"): b(vs),
         ram("tia_st"): b(st), ram("t_ast"): w(tast),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) | (0x200 if rng.random() < 0.85 else 0)),
         ram("sched_flags2"): w(rng.getrandbits(16) | (0x4000 if rng.random() < 0.85 else 0)),
         ram("t_tco_min_tia_plaus"): w(pick(rng, 0, 0, 1)), ram("t_vs_min_tia_plaus"): b(pick(rng, 0, 0, 1)),
         ram("t_vs_tia_plaus"): b(pick(rng, 0, 1, 2)), ram("dtc_abc_tia"): b(pick(rng, 0)),
         ram("tia_min_tia_plaus_diag"): b(rng.choice((tia, tia + 1, rng.getrandbits(8)))),
         ram("tia_max_tia_plaus_diag"): b(rng.choice((tia, tia - 1, rng.getrandbits(8)))),
         "cal": c}
    for n in ("lv_n_max_isa_err", "lv_cam_err", "lv_lam_lim_1_err", "lv_pl", "dtc_status_work"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.4:
        # the plausibility check reached: no faults, the timers run down, the
        # coolant risen past its threshold
        v[ram("lv_cam_err")] = w(rng.getrandbits(16) & ~0x7580)
        v[ram("lv_lam_lim_1_err")] = w(rng.getrandbits(16) & ~3)
        v[ram("t_tco_min_tia_plaus")] = w(0)
        v[ram("t_vs_min_tia_plaus")] = b(0)
        # t_ast on its limit, tco - tco_st on its threshold (c - 40h)
        tast = rng.getrandbits(16)
        v[ram("t_ast")] = w(tast)
        c[cal("c_t_tia_plaus")] = w(rng.choice((tast - 1, tast - 1, tast)))
        d = rng.randint(0, 0xBF)
        v[ram("tco")] = b(d)
        v[ram("tco_st")] = b(0)
        c[cal("c_tco_tia_plaus")] = b(0)
        c[cal("c_tco_dif_tia_plaus")] = b(d + rng.choice((0x3F, 0x40, 0x40)))
        v[ram("vs")] = b(0)
        c[cal("c_vs_min_tia_plaus")] = b(0)
        c[cal("c_vs_tia_plaus")] = b(rng.choice((1, rng.getrandbits(8))))
        # the idle-time curve (descriptor 4C76H) constant, t_is on it
        k = rng.getrandbits(16)
        c[cal("ip_t_is_diag__tia_st")] = w(k) * 6
        v[ram("t_is")] = w(rng.choice((k, k + 1, k + 1, 0xFFFF)))
    return v


TESTS = [Case("Acq_TIA_Mes", inputs, returns=(), near=True, runs=8000)]
