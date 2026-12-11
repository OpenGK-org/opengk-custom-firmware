"""asw/cat/cat_ls.c against the assembly it replaced (cat_ls.a66).

p_lam_bank1 the bank structure at 0C74CH in most runs, the condition
words random, the round-robin counters 0, 1 or random, conf_cat_eff 1 or
not; Calc_Cat_Temp_Dly with the structure's state 4, the air mass
integral and delay near their limits, the rear signal near its limit, and in some runs the delay counting
down from a small air mass (a step of 0 becomes 1).
The groups with test_cur's or test_lam_close's inputs in two thirds of
the runs, lv_cam_ad_di_ivvt bit 9 set. R6-R9 random (the groups hand them on to the response diagnoses and the
controller's limits), R6-R9 compared after the call.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
import test_cur                                                # noqa: E402
import test_lam_close                                          # noqa: E402

REF = "c124538"     # last commit with the assembly version

BANK = 0xC74C


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    c = {}
    v = {ram("p_lam_bank1"): w(BANK if rng.random() < 0.9 else BANK + 2 * rng.randint(-4, 4)),
         ram("conf_cat_eff"): b(rng.choice((1, 1, 0, rng.getrandbits(8)))),
         ram("conf_lam"): b(rng.choice((1, 1, 0))),
         "R6": rng.getrandbits(16), "R7": rng.getrandbits(16), "R8": rng.getrandbits(16),
         "R9": rng.getrandbits(16), "cal": c}
    for n in ("div_ls_diag_10a", "div_ls_diag_2", "div_ls_diag_10b", "div_ls_diag_100"):
        v[ram(n)] = b(rng.choice((0, 0, 1, rng.getrandbits(8))))
    for n in ("lv_inh_int_puc_1", "lv_pl", "state_cat_diag", "lv_inh_fsd_cp", "state_lam_ctl",
              "lv_cam_ad_di_ivvt", "state_lam_ctl2", "ls_down_cur_carrier"):
        v[ram(n)] = w(rng.getrandbits(16))
    # Calc_Cat_Temp_Dly's inputs on their limits
    t, m, d, s = (rng.getrandbits(16) for _ in range(4))
    v[ram("temp_cat_word")] = w(rng.choice((t, t + 1, rng.getrandbits(16))))
    c[cal("c_temp_cat_dly_puc_min")] = w(t)
    c[cal("c_maf_int_puc_min")] = w(m)
    c[cal("c_maf_int_dly_puc_max")] = w(d)
    c[cal("c_vls_puc_dly_max_down")] = w(s)
    v[BANK + 0x62] = w(rng.getrandbits(16)) + w(rng.choice((0, 1, d, d + 1, rng.getrandbits(16)))) + \
        w(rng.choice((m, m + 1, rng.getrandbits(16))))
    v[BANK + 0x96] = w(rng.choice((s, s + 1, rng.getrandbits(16))))
    v[BANK + 0x106] = w(rng.choice((4, 4, 3, rng.getrandbits(16))))
    if rng.random() < 0.3:
        # the delay counting down: the step from a small air mass, down to 0
        v[ram("maf_kgh")] = w(rng.randint(0, 0xC0))
        v[ram("state_lam_ctl")] = w(int.from_bytes(v[ram("state_lam_ctl")], "little") | 1)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~4)
        v[ram("lv_inh_fsd_cp")] = w(int.from_bytes(v[ram("lv_inh_fsd_cp")], "little") | 2)
        v[ram("lv_inh_int_puc_1")] = w(int.from_bytes(v[ram("lv_inh_int_puc_1")], "little") & ~8)
        v[ram("temp_cat_word")] = w(0xFFFF)
        v[BANK + 0x106] = w(4)
        v[BANK + 0x96] = w(0)
    return v


def group(rng):
    """the groups' inputs; in a third of the runs the response diagnoses'
    (test_cur, with lv_cam_ad_di_ivvt bit 9 set so they use R8/R9) and in
    a third the controller's (test_lam_close, R6/R7), so the registers the
    groups hand on are used"""
    v = inputs(rng)
    r = rng.random()
    if r < 1 / 3:
        extra = test_cur.inputs(rng)
        k = test_cur.ram("lv_cam_ad_di_ivvt")
        extra[k] = (int.from_bytes(extra[k], "little") | 0x200).to_bytes(2, "little")
        extra["R9"] = rng.getrandbits(16)
    elif r < 2 / 3:
        extra = test_lam_close.inputs(rng)
        k = test_lam_close.ram("lv_cam_ad_di_ivvt")
        extra[k] = (int.from_bytes(extra[k], "little") | 0x200).to_bytes(2, "little")
    else:
        return v
    c = dict(v["cal"])
    c.update(extra.pop("cal", {}))
    v.update(extra)
    v["cal"] = c
    return v


P = ("R6", "R7", "R8", "R9")
TESTS = [Case("Calc_Cat_Temp_Dly", inputs, returns=(), preserves=P, runs=4000),
         Case("Set_lv_cam_ad_di_ivvt_b5d8", inputs, returns=(), runs=1000),
         Case("LS_Diag_Group_1", group, returns=(), preserves=P, runs=4000),
         Case("LS_Diag_Group_2", group, returns=(), preserves=P, runs=4000)]
