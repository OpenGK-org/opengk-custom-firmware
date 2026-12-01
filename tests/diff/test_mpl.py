"""asw/mpl.c against the assembly it replaced (mpl.a66): temperatures,
battery voltage and speed at, one off and far from their calibrated limits
(written into both images), the flags each set or clear; the dwell
calibration random (the firmware's own maps)."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "1e521a8"     # last commit with the assembly version


def b(v):
    return bytes([v & 0xFF])


def flags(rng, bits, p=0.4):
    w = rng.getrandbits(16)
    for x in bits:
        w &= ~(1 << x)
        if rng.random() < p:
            w |= 1 << x
    return w


def near(rng, v):
    return (v + rng.randint(-1, 1)) & 0xFF if rng.random() < 0.6 else rng.getrandbits(8)


def inputs(rng):
    tmax, vmax, nmax, wmax = (rng.getrandbits(8) for _ in range(4))
    return {
        ram("tco"): b(near(rng, tmax)), ram("tco_st"): b(near(rng, tmax)), ram("vb"): b(near(rng, rng.choice((vmax, wmax)))),
        ram("n_32"): b(near(rng, nmax)), ram("lv_pl"): flags(rng, (4,)),
        ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11, 14)),
        ram("lv_tco_c20c"): b(rng.getrandbits(8)), ram("lv_tco_c20b"): b(rng.getrandbits(8)),
        "cal": {cal("c_tco_max_mpl"): b(tmax), cal("c_vb_max_mpl"): b(vmax), cal("c_n_max_ign_mpl"): b(nmax),
                cal("c_vb_wdt_max"): b(wmax), cal("c_ign_mpl_crk_max"): b(rng.getrandbits(8)),
                cal("c_td_ini"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_td_t_mpl"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_td_wdt_fac_ini"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_td_wdt_fac_max"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_td_as"): rng.getrandbits(16).to_bytes(2, "little")},
    }


TESTS = [
    Case("Calc_MPL_IGA_ACT", inputs, returns=(), runs=3000),
    Case("Calc_TD_Dwell_Base", inputs, returns=(), runs=500),
    Case("Calc_TD_Dwell_Base_2", inputs, returns=(), runs=1500),
    Case("Lookup_Dc20c_Tco", inputs, returns=(), runs=500),
]
