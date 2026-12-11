"""asw/sys/sys_mtv.c against the assembly it replaced (sys_mtv.a66).

Calc_Fac_MTV: st_mtv 0-3 or random, the travel counter, the request and
the threshold around each other and c_mtv_ctr_max (0, 1, small or
random), the timers 0, 1 or random, the battery around its minimum, the
ports P3, P6 and P8 random (P8 compared afterwards), lv_conf_mtv bit 3
set in most runs. Calc_MTV_Ctr, Set_Conf_MTV, Set_lv_inh_fsd_cp: the same
inputs, c_conf_mtv and c_mtv_req 0, 1 or random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "fb17ee3"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    mx = rng.choice((0, 1, 2, rng.randint(3, 20), rng.getrandbits(8)))
    a, c, t = (rng.choice((0, 1, mx, mx - 1, mx + 1, rng.randint(0, 20), rng.getrandbits(8))) & 0xFF
               for _ in range(3))
    vb = rng.getrandbits(8)
    v = {"P3": rng.getrandbits(16), "P6": rng.getrandbits(16), "P8": rng.getrandbits(16),
         ram("st_mtv"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("mtv_ctr"): b(c), ram("mtv_req"): b(a), ram("thd_mtv"): b(t),
         ram("t_mtv_hold"): w(rng.choice((0, 0, 1, rng.getrandbits(16)))),
         ram("t_mtv_operate"): w(rng.choice((0, 0, 1, rng.getrandbits(16)))),
         ram("vb"): b(rng.choice((vb, vb + 1, vb - 1, rng.getrandbits(8)))),
         ram("ctr_mtv_restart"): b(rng.getrandbits(8)),
         ram("lv_conf_mtv"): w(rng.getrandbits(16) | rng.choice((8, 8, 8, 0))),
         "cal": {cal("c_mtv_ctr_max"): b(mx), cal("c_vb_min_mtv"): b(vb),
                 cal("c_conf_mtv"): b(rng.choice((0, 1, rng.getrandbits(8)))),
                 cal("c_mtv_req"): b(rng.choice((0, 1, 1, rng.getrandbits(8))))}}
    for n in ("lv_cam_ad_di_ivvt", "lv_im_p8_p7", "state_mtv", "lv_ecu_stat", "lv_inh_fsd_cp", "fac_mtv",
              "mtv_pos_sr"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("c_t_mtv_hld", "c_t_mtv_hld_end", "c_t_mtv_ini", "c_t_mtv_ini_hld", "c_t_mtv_operate_max"):
        v["cal"][cal(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Calc_Fac_MTV", inputs, returns=("P8",), runs=15000),
         Case("Calc_MTV_Ctr", inputs, returns=("P8",), runs=2000),
         Case("Set_Conf_MTV", inputs, returns=(), runs=300),
         Case("Set_lv_inh_fsd_cp", inputs, returns=(), runs=1000)]
