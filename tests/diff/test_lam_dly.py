"""asw/lam/lam_dly.c against the assembly it replaced (lam_dly.a66).

p_lam_bank1 points to a structure in RAM (0CE00H; 0D800H and up is
flash), its lambda words, window limits and integral/sum fields drawn
around the calibrated limits (set in calibration), the flag words random
with the gates mostly open; the filtered speed and air mass near the
measured ones so both steadiness results occur. Calc_Lam_Dly_PI and
ClrBits_Dfd6a_afc (dyw.c, near) run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b64fb4e"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, on=(), p=0.8):
    x = rng.getrandbits(16)
    for n in on:
        x = x | 1 << n if rng.random() < p else x & ~(1 << n)
    return w(x)


def inputs(rng):
    word = lambda: rng.choice((0, 1, 0x7FFF, 0x8000, rng.getrandbits(8), rng.getrandbits(16)))  # noqa: E731
    lmv = rng.getrandbits(16)
    dyw, mdyw, ndyw = rng.getrandbits(10), rng.getrandbits(12), rng.getrandbits(10)
    integ, kgh = rng.getrandbits(15), rng.getrandbits(16)
    # the limit sometimes exactly where one step of the integral lands
    imin = rng.choice((integ + (kgh * 0x7FF >> 16), integ, rng.getrandbits(16)))
    smin = rng.getrandbits(12)
    smax = smin + rng.getrandbits(12) if rng.random() < 0.9 else rng.getrandbits(12)
    maf, n = rng.getrandbits(16), rng.getrandbits(14)
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x0A: w(word()), BANK + 0x1E: w(word()), BANK + 0x12: w(word()), BANK + 0x14: w(word()),
         BANK + 0x0E: w(lmv), BANK + 0x58: w(lmv + rng.randint(-2 * dyw, 2 * dyw)),
         BANK + 0x5A: w(rng.choice((integ, integ, imin - 1, 0, rng.getrandbits(16)))),
         BANK + 0x5C: b(rng.getrandbits(4)), BANK + 0x5E: w(rng.choice((smin, smax, rng.getrandbits(16)))),
         BANK + 0x106: w(rng.choice((4, 4, 3))), BANK + 0x126: b(rng.getrandbits(8)),
         BANK + 0x4C: w(word()), BANK + 0x50: w(word()), BANK + 0x54: w(word()),
         ram("maf_word"): w(maf), ram("maf_mmv_dly"): w(maf + rng.randint(-2 * mdyw, 2 * mdyw)),
         ram("n_C93C"): w(n), ram("n_mmv_dly"): w(n + rng.randint(-2 * ndyw, 2 * ndyw)),
         ram("maf_kgh"): w(kgh), ram("lv_tps_f4b6"): b(rng.getrandbits(8)),
         ram("cp_state"): w(rng.choice((4, 4, 0, 2))), ram("cl_mmv"): w(rng.getrandbits(16)),
         ram("tco"): b(rng.getrandbits(8)), ram("lv_cat_diag_cond"): b(rng.getrandbits(8)),
         ram("lv_inh_int_puc_1"): flags(rng, (4,), 0.2), ram("state_lam_ctl"): flags(rng, (0,)),
         ram("ls_down_cur_carrier"): flags(rng, (0,)), ram("state_lam_ctl2"): w(rng.getrandbits(16)),
         ram("obd_sf"): flags(rng, (13,)), ram("lv_cam_ad_di_ivvt"): flags(rng, (9,), 0.3),
         ram("state_cat_diag"): w(rng.getrandbits(16)),
         "cal": {cal("c_lam_mv_dyw_dly"): w(dyw), cal("c_maf_dyw_dly"): w(mdyw), cal("c_n_dyw_dly"): w(ndyw),
                 cal("c_maf_int_min_ldc_dly"): w(imin), cal("c_tps_grd_sum_dly_min"): w(smin),
                 cal("c_tps_grd_sum_dly_max"): w(smax),
                 cal("c_tps_grd_dec_dly_sum"): b(rng.choice((0, 1, 4, rng.getrandbits(8)))),
                 cal("c_ti_tco_ad_min"): b(rng.getrandbits(7)), cal("c_lam_temp_min_cat_dly"): b(rng.getrandbits(7)),
                 cal("c_cat_diag_max_dly"): b(rng.choice((0xFF, rng.getrandbits(8))))}}
    return v


TESTS = [Case("Calc_Cat_VLS_Diag", inputs, returns=(), runs=5000),
         Case("Calc_MAF_MMV_Dly", inputs, returns=(), runs=8000),
         Case("Filt_Lam_Dly_I_Ad", inputs, returns=(), runs=500),
         Case("Reset_Lam_Dly_T_Dly_I", inputs, returns=(), runs=100),
         Case("Calc_Lam_Dly_CatFac", inputs, returns=(), runs=500)]
