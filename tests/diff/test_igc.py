"""asw/igc.c against the assembly it replaced (igc.a66).

ctr_cyl_knk 0-3 mostly (sometimes random); the raw durations around
0BFFFH, 0 and small; the stored durations with bit 15 either way, 0, or
around 7FFH; the hold 0, 1 or random; the gates mostly open; speed and
coolant around their limits (set in calibration). The DTC records run
as they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "94e87b3"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    nmax, tmin = rng.getrandbits(8), rng.getrandbits(8)
    raw = lambda: w(rng.choice((0, 1, 0xBFFF, 0xC000, rng.getrandbits(16), rng.getrandbits(12))))  # noqa: E731
    dur = lambda: w(rng.choice((0, 0x8000, 0x7FE, 0x7FF, 0x800, rng.getrandbits(12), rng.getrandbits(16))))  # noqa: E731
    v = {ram("ctr_cyl_knk"): b(rng.choice((0, 1, 2, 3, 0, 1, 2, 3, rng.getrandbits(8)))),
         0xFA42: b"".join(raw() for _ in range(4)), 0xF700: b"".join(dur() for _ in range(4)),
         ram("dly_igc_diag"): b(rng.choice((0, 0, 0, 1, rng.getrandbits(8)))),
         ram("n_32"): b(rng.choice((nmax, nmax - 1, rng.getrandbits(8)))),
         ram("tco"): b(rng.choice((tmin, tmin - 1, rng.getrandbits(8), 0xFF))),
         ram("lv_inj_pattern"): w(rng.choice((0, 0, 0, rng.getrandbits(16)))),
         ram("msk_inj_cyl_ok"): b(rng.choice((0, 0, 0, rng.getrandbits(8)))),
         ram("mpl_iga_act"): b(rng.choice((0, 0, 0, 1))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) | (0x800 if rng.random() < 0.85 else 0)),
         "cal": {cal("c_igc_dur_n_max_diag"): b(nmax), cal("c_tco_igc_dur_min"): b(tmin)}}
    for n in ("lv_conf_mis", "lv_dur_igc_0_err", "msk_cyl_igc_off", "igc_diag_mis", "maf_word_byte_1_", "inh_iv_as",
              "inh_iv_mis", "imob_inj_cut"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little") if n in ("lv_conf_mis", "lv_dur_igc_0_err") else \
            b(rng.getrandbits(8))
    for n in ("lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_cam_err"):
        v[ram(n)] = w(rng.getrandbits(16) & (rng.getrandbits(16) if rng.random() < 0.3 else 0))
    return v


TESTS = [Case("Diag_IGC_Duration", inputs, returns=(), runs=10000),
         Case("Diag_IGC_Misfire", inputs, returns=(), runs=200)]
