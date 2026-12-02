"""asw/ti/ti_vo.c against the assembly it replaced (ti_vo.a66).

The overlap and its last value near each other (around the hysteresis),
the delays, accumulators and factors random with small and extreme
values, the flags random, the coolant near its threshold; the maps are
the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "fab72be"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 0x200),
                       -rng.randrange(0, 0x200) & 0xFFFF, rng.getrandbits(16)))


def inputs(rng):
    vo = rng.getrandbits(16)
    v = {ram("vo"): vo.to_bytes(2, "little"),
         ram("vo_prev_wf"): ((vo + rng.randrange(-300, 301)) & 0xFFFF if rng.random() < 0.7
                             else rng.getrandbits(16)).to_bytes(2, "little"),
         ram("tco"): bytes([rng.choice((0, 0x40, 0x60, 0x80, 0xFF, rng.getrandbits(8)))]),
         ram("fac_wf_vo_fdout"): bytes([rng.choice((0, 0x80, rng.getrandbits(8)))])}
    for n in ("vo_1", "tib", "tib_int", "fac_tco_st_cor_wf_pos_vo", "fac_tco_st_cor_wf_neg_vo"):
        v[ram(n)] = w(rng).to_bytes(2, "little")
    v[ram("vo_fast_wf_z0")] = b"".join(w(rng).to_bytes(2, "little") for _ in range(8))
    for n in ("tib_int_vo_lo", "ti_vo_fb_lo"):
        v[ram(n)] = rng.choice((0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32))).to_bytes(4, "little")
    for n in ("lv_pl", "lv_carb_err", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    v[ram("tco_st")] = bytes([rng.getrandbits(8)])
    c = {}
    for n in ("c_fil_wf_neg_vo", "c_fil_wf_pos_vo", "c_tco_vo_cor_thd", "lc_tib_int_fdout_ena",
              "lc_wf_vo_cor_ena_global"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x80, 0xFF, rng.getrandbits(8)))])
    for n in ("c_ti_dif_wf_vo_thd", "c_ti_wf_vo_thd", "c_vo_chg_hys"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_Fac_WF_VO_Fdout_B95A", 50), ("Calc_Fac_WF_VO", 300), ("WallFilm_VO_Comp", 8000),
          ("Calc_FAC_WF_VO_Fdout", 1000))]
