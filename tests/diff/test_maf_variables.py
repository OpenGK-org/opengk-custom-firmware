"""asw/maf/maf_variables.c against the assembly it replaced (maf_variables.a66).

Calc_Map_Drv1 is near (CALLA from Calc_MAF_Variables): the harness calls
it near. The flow words are drawn from small to saturating and often near
each other (maf_word against maf_mes_fil, the model against the meter, so
the ramp and its end both run); the gate flags random with each gate
open about half the time; maf_dif's hysteresis around the drawn change.
Calc_MAF_Variables runs its whole chain of callees (the pressure models,
the MAF/throttle diagnosis) on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3a92f15"     # last commit with the assembly version

WORDS = ("maf_kgh_mes", "maf_mdl_mv", "maf_kgh", "eff_vol_slop", "map_fg_pred", "eff_vol_ofs",
         "n_C93C", "maf_mes", "maf_mmv", "t_ast", "map_drv1", "map_drv1_prev", "t_seg_av", "map",
         "prs_up_thr", "prs_ex", "amp")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def word(rng):
    return rng.choice((0, 1, 0xFFFF, 0x8000, 0x7FFF)) if rng.random() < 0.15 else \
        rng.getrandbits(rng.choice((6, 10, 13, 16)))


def flags(rng, bits, p=0.5):
    x = rng.getrandbits(16)
    for b in bits:
        x = x | 1 << b if rng.random() < p else x & ~(1 << b)
    return w(x)


def inputs(rng):
    v = {ram(n): w(word(rng)) for n in WORDS}
    fil = word(rng)
    lgrd = rng.choice((0, 1, 50, rng.getrandbits(12)))
    v[ram("maf_mes_fil")] = w(fil)
    v[ram("maf_word")] = w(rng.choice((fil + rng.randint(-2 * lgrd - 2, 2 * lgrd + 2), word(rng))))
    v[ram("tia")] = bytes([rng.getrandbits(8)])
    v[ram("n_32")] = bytes([rng.getrandbits(8)])
    for n, bits, p in (("lv_cp_set_close", (14,), 0.7), ("lv_cdn_diag_maf_dif_ch_int", (11,), 0.3),
                       ("lv_pl", (4, 9), 0.5), ("lv_err_tps_det", (4, 10), 0.2),
                       ("lv_amp_ad_rst", (11, 13), 0.3), ("lv_cat_diag_inh_1", (15,), 0.2),
                       ("lv_ch", (3,), 0.7), ("lv_ct", (0,), 0.7), ("abs_def", (2,), 0.3),
                       ("lv_maf_puls", (1, 2), 0.5)):
        v[ram(n)] = flags(rng, bits, p)
    v["cal"] = {cal("c_maf_mes_fil_cssm_lgrd"): w(lgrd),
                cal("lc_maf_mes_im_mdl"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
                cal("c_t_min_ast_ch_maf_mes_fil"): w(rng.choice((0, rng.getrandbits(16)))),
                cal("c_maf_dif_min_ch_cssm"): w(rng.choice((0xFFFF, rng.getrandbits(16)))),
                cal("c_maf_mmv_hys"): w(rng.choice((0, 0x7FFF, rng.getrandbits(16))))}
    return v


TESTS = [Case("Calc_MAF_Variables", inputs, returns=(), runs=6000),
         Case("Set_lv_maf_puls", inputs, returns=(), runs=500),
         Case("Calc_MAF_Model_Const", inputs, returns=(), runs=1000),
         Case("Calc_AMP_Pred", inputs, returns=(), runs=1000),
         Case("Calc_Map_Drv1", inputs, returns=(), runs=3000, near=True)]
