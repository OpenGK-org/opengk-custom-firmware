"""asw/ch.c against the assembly it replaced (ch.a66).

The ambient pressure and air temperature at start around their minimums
(written into both images), the coolant temperature at start random (the
firmware's own curves); the heating times 0, 1 or random; each flag that
ends heating alone or none; the MAF integral around its maximum; the event
log full or not.
"""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version


def flags(rng, bits, p=0.2):
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < p:
            w |= 1 << b
    return w


def near8(rng, v):
    return (v + rng.randint(-1, 1)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)


def inputs(rng):
    amin, tmin, vmax, dri, acin, imax = (rng.getrandbits(16), rng.getrandbits(8), rng.getrandbits(8),
                                         rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(16))
    w = rng.getrandbits(5)
    return {
        ram("amp_ad"): (amin + rng.randint(-1, 1)) & 0xFFFF, ram("tia_st"): bytes([near8(rng, tmin)]),
        ram("tco_st"): bytes([rng.getrandbits(8)]), ram("tco"): bytes([near8(rng, rng.choice((dri, acin)))]),
        ram("vs"): bytes([near8(rng, vmax)]),
        ram("lv_cat_f6fc"): rng.choice((0, 1, 2, rng.getrandbits(16))),
        ram("lv_cat_f6fe"): rng.choice((0, 1, 2, rng.getrandbits(16))),
        ram("lv_ch"): flags(rng, (3, 4, 5), 0.5), ram("abs_def"): flags(rng, (2,), 0.5),
        ram("lv_im_acin"): flags(rng, (4,), 0.5), ram("lv_cam_err"): flags(rng, (2, 3, 5), 0.1),
        ram("lv_dur_igc_0_err"): flags(rng, (13, 14), 0.1), ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11,)),
        ram("lv_pl"): flags(rng, (4,)), ram("maf_int_ch"): (imax - rng.randint(0, 0x200)) & 0xFFFF,
        ram("maf_kgh"): rng.getrandbits(16), ram("tq_lo_wr"): bytes([w]),
        ram("tq_lo_rd"): bytes([(w + 1) & 31 if rng.random() < 0.5 else rng.getrandbits(5)]),
        "cal": {cal("c_amp_ad_min_ch"): amin.to_bytes(2, "little"), cal("c_tia_st_min_ch"): bytes([tmin]),
                cal("c_iga_vs_max_ch"): bytes([vmax]), cal("c_tco_dri_min_ch"): bytes([dri]),
                cal("c_tco_acin_min_ch"): bytes([acin]), cal("c_maf_int_ch_max"): imax.to_bytes(2, "little")},
    }


TESTS = [
    Case("CatHeat_Coord", inputs, returns=(), runs=2000),
    Case("Calc_CatHeat_State_2", inputs, returns=(), runs=3000),
    Case("Calc_MAF_Int_CH", inputs, returns=(), runs=2000),
    Case("Queue_CatHeat_State", inputs, returns=(), runs=500),
    Case("Reset_lv_ch_294", inputs, returns=(), runs=100),
]
