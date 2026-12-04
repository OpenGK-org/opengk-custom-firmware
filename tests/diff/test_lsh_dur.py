"""asw/lsh/lsh_dur.c against the assembly it replaced (lsh_dur.a66).

Calc_LSH_Up_Loop (far, from the task table) with conf_lam 0-3 or random;
the state word 0-6 or random; the battery around the protection limit and
the voltage maximum; the timers (t_lsh_up, its tolerance and limit
counters) around their limits, 0 or 0FFh; the voltage around the
tolerance, the limit and the map's value (the map constant in some runs);
lv_maf_puls random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4755678"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(8))) & 0xFF


def inputs(rng):
    c = {}
    vb = rng.getrandbits(8)
    c[cal("c_vb_prot_max")] = b(rng.choice((vb, vb - 1, vb + 1, 0xFF, rng.getrandbits(8))))
    c[cal("c_v_efc_lsh_up_max")] = b(near(rng, vb))
    v = rng.getrandbits(8)
    mp = rng.getrandbits(8)
    if rng.random() < 0.5:
        c[cal("ip_v_efc_lsh_up_ctl__n__teg_dyn")] = b(mp) * 36
    for k in ("c_v_efc_lsh_up_tol", "c_v_efc_lsh_up_lim"):
        c[cal(k)] = b(near(rng, v))
    t, tol, lim = rng.getrandbits(8), rng.getrandbits(8), rng.choice((0, 0, 1, rng.getrandbits(8)))
    c[cal("c_t_lsh_rise")] = b(near(rng, t))
    c[cal("c_t_lsh_temp_thd")] = b(near(rng, t))
    c[cal("c_t_lsh_up_tol")] = b(near(rng, tol))
    c[cal("c_t_lsh_up_lim")] = b(near(rng, lim))
    c[cal("c_inc_v_efc")] = b(rng.choice((1, 10, rng.getrandbits(8))))
    c[cal("c_dec_v_efc")] = b(rng.choice((1, 10, rng.getrandbits(8))))
    return {ram("conf_lam"): b(rng.choice((0, 1, 1, 2, 3, rng.getrandbits(8)))),
            ram("lsh_up_bank_1_state_lsh_up"): w(rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(16)))),
            ram("vb"): b(vb),
            ram("lsh_up_bank_1_t_lsh_up"): b(rng.choice((t, 0xFF, 0xFE, rng.getrandbits(8)))),
            ram("lsh_up_bank_1_v_efc_lsh_up"): b(rng.choice((v, v + 1, v - 1, mp, mp - 1, rng.getrandbits(8)))),
            ram("lsh_up_bank_1_t_lsh_up_tol"): b(rng.choice((tol, tol - 1, 0, rng.getrandbits(8)))),
            ram("lsh_up_bank_1_t_lsh_up_lim"): b(rng.choice((lim, lim - 1, 0, 0, rng.getrandbits(8)))),
            ram("lv_maf_puls"): w(rng.getrandbits(16)),
            "cal": c}


TESTS = [Case("Calc_LSH_Up_Loop", inputs, returns=(), runs=5000)]
