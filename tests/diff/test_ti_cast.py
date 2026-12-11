"""asw/ti/ti_cast.c against the assembly it replaced (ti_cast.a66).

The configuration and state flags random (automatic, catalyst, A/C, idle,
crank fault, warm restart); the start and warm-up factors (0 in some runs,
which skips their part); the temperatures, speeds, air mass and pressures,
the cycle counters (maf_wf_init up to FFFFh) random; c_ti_min around the
result. The tables are the calibration's, but for the fuel-evaporation
share's two (data at 969FAH and 95721H), randomized in half the runs: as
calibrated, their product stays below 4000H and the share is always 80H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4883f46"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    v = {ram("amp"): w(rng.getrandbits(16)), ram("map"): w(rng.getrandbits(16)),
         ram("n_32"): b(rng.getrandbits(8)), ram("maf_word_byte_1_"): b(rng.getrandbits(8)),
         ram("maf_fac_alti_mmv"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)),
         ram("tco"): b(rng.getrandbits(8)), ram("vo"): w(rng.getrandbits(16)),
         ram("fac_wf_vo_fdout"): b(rng.getrandbits(8)),
         ram("ti_tco_wup"): b(rng.choice((0, rng.getrandbits(8)))),
         ram("ti_tco_wup_asr"): b(rng.choice((0, rng.getrandbits(8)))),
         ram("cycnr_st_ast"): w(rng.getrandbits(16)), ram("tco_eng_start"): b(rng.getrandbits(8)),
         ram("maf_as_base"): b(rng.getrandbits(8)),
         ram("maf_wf_init"): w(rng.choice((0xFFFF, 0xFFFE, 0, rng.getrandbits(16)))),
         ram("n_C93C"): w(rng.getrandbits(16)), ram("maf_word"): w(rng.getrandbits(16)),
         ram("ti_cor_ivvt"): b(rng.getrandbits(8)),
         "cal": {cal("c_ti_min"): w(rng.getrandbits(rng.choice((8, 12, 16)))),
                 cal("lc_ena_vo_cor_pl"): b(rng.choice((0, 1))), cal("c_ti_fac"): w(rng.getrandbits(16))}}
    for n in ("lv_conf_mis", "lv_act_aj", "lv_cdn_diag_maf_dif_ch_int", "lv_ast", "lv_maf_trim", "lv_crk_tooth_err"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        v["cal"][0x969FA] = rng.randbytes(64)
        v["cal"][0x95721] = rng.randbytes(64)
    return v


TESTS = [Case("Calc_TI_WUP", inputs, returns=(), runs=4000),
         Case("Calc_AST_Enrich_2", inputs, returns=(), runs=500),
         Case("Calc_TI_CAST", inputs, returns=(), runs=3000),
         Case("Calc_TI_Base_Map", inputs, returns=("R4",), runs=3000),
         Case("Calc_TIB", inputs, returns=(), runs=3000)]
