"""asw/lsh/lsh_di.c against the assembly it replaced (lsh_di.a66).

Set_lv_cam_ad_di_ivvt_6464 (far, from the task table): lv_cam_ad_di_ivvt
random (bit 12 the call's half, bit 11 the factor's saturation), conf_lam
2 or not; the state word 0-6 or random; the battery around its limit, the
catalyst temperature and the resistance around theirs; the preheat time
around its steps and maximum; the duty map constant in most runs, the duty
around it and the ramp step around their distance; the integral map
constant (8000H, no change, in some runs) and the factor around its
limits; the limit timer around its maximum.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e1831bb"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def inputs(rng):
    c = {}
    vb, tc, rd = rng.getrandbits(8), rng.getrandbits(16), rng.getrandbits(16)
    c[cal("c_vb_lsh_max")] = b(rng.choice((vb, vb - 1, vb + 1, 0xFF, 0xFF)))
    c[cal("c_temp_cat_lsh_down")] = w(near(rng, tc, 16))
    c[cal("c_r_down_min_prev")] = w(near(rng, rd, 16))
    c[cal("c_r_down_sp_ls")] = w(rng.getrandbits(16))
    t = rng.getrandbits(8)
    for k in ("c_t_lsh_down_prev_1", "c_t_lsh_down_prev_2", "c_t_lsh_down_prev_3", "c_t_lsh_down_prev_max"):
        c[cal(k)] = b(near(rng, t))
    d = rng.getrandbits(8)
    if rng.random() < 0.7:
        c[cal("ip_lshpwm_down__n__maf")] = b(d) * 36
    pwm = rng.choice((d, d + 1, d - 1, rng.getrandbits(8)))
    c[cal("c_lsh_down_lgrd")] = b(rng.choice((abs(d - pwm), abs(d - pwm) - 1, 0, rng.getrandbits(8))))
    fac = rng.getrandbits(16)
    if rng.random() < 0.5:
        c[cal("ip_lshpwm_i__r_dif_down_ls_1")] = w(rng.choice((0x8000, 0x8001, 0x7FFF))) * 8
    c[cal("c_fac_lshpwm_down_i_max")] = w(rng.choice((fac, fac + 1, fac - 1, 0xFFFF, rng.getrandbits(16))))
    c[cal("c_fac_lshpwm_down_i_min")] = w(rng.choice((fac, fac + 1, fac - 1, 0, rng.getrandbits(16))))
    tl = rng.getrandbits(8)
    c[cal("c_t_lshpwm_down_lim_max")] = b(near(rng, tl))
    c[cal("c_lshpwm_down_as")] = b(rng.choice((0, 1, -1, rng.getrandbits(8))))
    return {ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)),
            ram("conf_lam"): b(rng.choice((2, 1, rng.getrandbits(8)))),
            ram("lam_bank_1_lsh_down_struct_state_lsh_down"): w(rng.choice((0, 1, 2, 3, 4, 4, 5, 6,
                                                                         rng.getrandbits(16)))),
            ram("vb"): b(vb), ram("temp_cat_word"): w(tc), ram("lam_bank_1_ls_cur_struct_r_down_ls"): w(rd),
            ram("lam_bank_1_lsh_down_struct_t_lsh_down_prev"): b(rng.choice((t, t + 1, t - 1, 0xFF))),
            ram("lam_bank_1_lsh_down_struct_lshpwm_down"): b(pwm),
            ram("lam_bank_1_lsh_down_struct_fac_lshpwm_down_ctl"): w(fac),
            ram("lam_bank_1_lsh_down_struct_t_lshpwm_down_lim"): b(rng.choice((tl, tl - 1, 0))),
            "cal": c}


TESTS = [Case("Set_lv_cam_ad_di_ivvt_6464", inputs, returns=(), runs=6000)]
