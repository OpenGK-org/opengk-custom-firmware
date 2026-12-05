"""asw/sys/sys_er.c against the assembly it replaced (sys_er.a66).

Each function (far). Calc_ER_Adapt_Precond: the temperatures and the
pressure around their limits, the carrier's bit 0 and the fault words
clear in most runs (each word random, or one bit set, in the others);
the result in USR0. Check_ER_Adapt_State: the state 0-3 or random, the
enable flags random. Calc_Conf_Mis: the coding 0 or not.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "774f962"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def fault(rng):
    return rng.choice((0, 0, 0, 1 << rng.randint(0, 15), rng.getrandbits(16)))


def precond(rng):
    c = {}
    ts, ti, t, a = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(16)
    c[cal("c_tco_min_ad_fuel")] = b(near(rng, ts - 1))
    c[cal("c_tco_max_ad_fuel")] = b(near(rng, ts + 1))
    c[cal("c_tia_min_ad_fuel")] = b(near(rng, ti - 1))
    c[cal("c_tia_max_ad_fuel")] = b(near(rng, ti + 1))
    c[cal("c_tco_deac_ad_fuel")] = b(near(rng, t + 1))
    c[cal("c_amp_ad_min_ad_fuel")] = w(near(rng, a - 1, 16))
    return {ram("lam_bank_1_lam_up_lam_up_carrier"): w(rng.getrandbits(16) & ~rng.choice((1, 1, 0))),
            ram("tco_st"): b(ts), ram("tia_st"): b(ti), ram("tco"): b(t), ram("amp_ad"): w(a),
            ram("lv_cam_err"): w(fault(rng)), ram("lv_lam_lim_1_err"): w(fault(rng)),
            ram("lv_dur_igc_0_err"): w(fault(rng)), ram("lv_cps_err"): w(fault(rng)),
            ram("lv_er_carb_b4"): w(fault(rng)), "cal": c}


def state(rng):
    return {ram("er_ad_state"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
            ram("lv_carb_err"): w(rng.getrandbits(16)), ram("lv_lam_fd2c"): w(rng.getrandbits(16)),
            ram("lv_ch"): w(rng.getrandbits(16))}


def conf(rng):
    return {"cal": {cal("c_conf_imob"): b(rng.choice((0, 0, 1, rng.getrandbits(8))))},
            ram("lv_conf_mis"): w(rng.getrandbits(16)), ram("bl_mode_status_flags"): w(rng.getrandbits(16))}


TESTS = [Case("Calc_ER_Adapt_Precond", precond, returns=("USR0",), runs=6000),
         Case("Check_ER_Adapt_State", state, returns=("USR0",), runs=2000),
         Case("Calc_Conf_Mis", conf, returns=(), runs=300)]
