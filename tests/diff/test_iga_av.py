"""asw/iga/iga_av.c against the assembly it replaced (iga_av.a66).

The gates (lv_ast bit 6, lv_iga_tra_knk bit 0, lv_pl bit 4, lv_ch bit 15)
random; the manual switch mostly off; the cylinder offsets often adding
to 0 (so the angle is held between iga_min and iga_sp_max_1) and the
angles, limits and the start ramp (iga_st_ramp) around each other,
including on them; the 10-step counter div_eff_iga on each step. The
routines Calc_EFF_IGA calls run as they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b12e576"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    a = rng.getrandbits(8)
    near = lambda d=2: (a + rng.randint(-d, d)) if rng.random() < 0.7 else rng.getrandbits(8)  # noqa: E731
    asc = rng.choice((0, rng.getrandbits(8)))
    v = {ram("iga_bas_cor"): b(near(4)), ram("iga_min"): b(near()), ram("iga_sp"): b(near()),
         ram("iga_st"): b(near()), ram("iga_st_ramp"): b(near()), ram("iga_st_ramp_dec"): b(rng.getrandbits(8)),
         ram("iga_st_ramp_x10"): w(rng.choice((near() * 10, rng.getrandbits(16), rng.getrandbits(4)))),
         0xF487: bytes(rng.choice((0, 0, rng.getrandbits(8), rng.getrandbits(3))) for _ in range(4)),
         ram("div_eff_iga"): b(rng.choice((rng.randrange(11), rng.getrandbits(8)))),
         ram("iga_mv_adj_knk_s"): b(rng.getrandbits(8)), ram("iga_mv_knk_fil"): b(rng.getrandbits(8)),
         ram("iga_ref_cor"): b(rng.getrandbits(8)), ram("iga_dif_min"): b(rng.getrandbits(8)),
         ram("tco"): b(rng.getrandbits(8)),
         "cal": {cal("c_iga_as"): b(asc),
                 cal("c_iga_as_0"): bytes(rng.choice((-asc, -asc, rng.getrandbits(8))) & 0xFF for _ in range(4)),
                 cal("lc_iga_man_act"): b(rng.choice((0, 0, 0, 1, rng.getrandbits(8)))),
                 cal("c_iga_man"): b(near()), cal("c_iga_ini"): b(rng.getrandbits(8)),
                 cal("lc_iga_st_ena"): b(rng.choice((0, 1))), cal("c_crlc_iga_knk"): b(rng.getrandbits(8))}}
    for n in ("lv_ast", "lv_iga_tra_knk", "lv_pl", "lv_ch"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Calc_IGA_Av", inputs, returns=(), runs=300),
         Case("Reset_Eff_IGA_Av", inputs, returns=(), runs=300),
         Case("Init_IGA_St_Ramp", inputs, returns=(), runs=1000),
         Case("ClrBits_lv_ch", inputs, returns=(), runs=100),
         Case("Calc_IGA_AV_CYL", inputs, returns=(), runs=8000),
         Case("Calc_IGA_Av_Gen", inputs, returns=(), runs=8000),
         Case("Calc_EFF_IGA", inputs, returns=(), runs=3000)]
