"""asw/fsd.c against the assembly it replaced (fsd.a66).

p_lam_bank1 points to a structure in RAM (0CE00H, clear of the variables
used); its adaptation words (+0AH, +1AH, +1EH) and the limits they meet
(c_lam_max/min_fsd, c_ti_ad_fac_max/min_fsd) are drawn so both sides of
each are reached, and the sums at +1BEH..+1C6H sit around their
calibrated maxima. The flag words random with the gates mostly open; the
DTC records run as they are on random RAM (see test_dtc_fsd).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "aa6254a"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def flags(rng, on=(), off=(), p=0.85):
    x = rng.getrandbits(16)
    for b in on:
        x = x | 1 << b if rng.random() < p else x & ~(1 << b)
    for b in off:
        x = x & ~(1 << b) if rng.random() < p else x | 1 << b
    return w(x)


def near(rng, x):
    return x + rng.randint(-2, 2) if rng.random() < 0.7 else rng.getrandbits(16)


def inputs(rng):
    lam_max = rng.randint(0, 0x2000)
    lam_min = -rng.randint(0, 0x2000)
    fac_max, fac_min = rng.getrandbits(16), rng.getrandbits(16)
    t_max, t_min, t_rst = (rng.choice((0, 1, 5, 100, rng.getrandbits(16))) for _ in range(3))
    stop = rng.getrandbits(8)
    dev = rng.choice((lam_max, lam_min, 0, rng.getrandbits(15)))
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x0A: w(dev + rng.randint(-3, 3)), BANK + 0x1A: w(rng.choice(
             (fac_max - 0x8000, fac_min - 0x8000, rng.getrandbits(16))) + rng.randint(-1, 1)),
         BANK + 0x1E: w(rng.choice((0, rng.randint(-8, 8), rng.getrandbits(16)))),
         BANK + 0x1BE: w(near(rng, t_max)), BANK + 0x1C0: w(near(rng, t_min)),
         BANK + 0x1C2: w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         BANK + 0x1C4: bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         BANK + 0x1C6: w(rng.choice((max(t_max, t_min) + 0x9C4 + rng.randint(-2, 1), rng.getrandbits(16)))),
         ram("lv_inh_fsd_cp"): flags(rng, on=(1,), off=(6, 7)),
         ram("obd_sf"): flags(rng, on=(13,)),
         ram("state_lam_ctl"): flags(rng, on=(0,)),
         ram("lv_cat_diag_inh_1"): flags(rng, off=(1,)),
         ram("lv_cps_err"): flags(rng, off=(4,)),
         ram("state_cat_diag"): flags(rng, off=(10, 11, 12), p=0.5),
         ram("lv_cam_ad_di_ivvt"): flags(rng, off=(9,), p=0.7),
         ram("cp_state"): w(rng.choice((0, 1, 4, 4, rng.getrandbits(16)))),
         ram("ctr_fsd_stop_tick"): bytes([rng.choice((0x31, 0x32, 0x33, rng.getrandbits(8)))]),
         ram("ctr_stop_fsd_new"): bytes([rng.choice((stop, stop - 1 & 0xFF, rng.getrandbits(8)))]),
         ram("conf_cat_eff"): bytes([rng.choice((1, 1, 0, rng.getrandbits(8)))]),
         "cal": {cal("c_lam_max_fsd"): w(lam_max), cal("c_lam_min_fsd"): w(lam_min),
                 cal("c_ti_ad_fac_max_fsd"): w(fac_max), cal("c_ti_ad_fac_min_fsd"): w(fac_min),
                 cal("c_t_sum_max_max_fsd"): w(t_max), cal("c_t_sum_min_max_fsd"): w(t_min),
                 cal("c_t_sum_rst_max_fsd"): w(t_rst), cal("c_stop_max_fsd"): bytes([stop])}}
    return v


TESTS = [Case("Calc_Inh_FSD_CP", inputs, returns=(), runs=8000),
         Case("Calc_Ctr_Stop_FSD", inputs, returns=(), runs=1000),
         Case("Calc_FSD_OBD2_Ratio", inputs, returns=(), runs=300),
         Case("Calc_Ctr_Stop_FSD_2", inputs, returns=(), runs=1000)]
