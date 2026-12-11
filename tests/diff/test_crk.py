"""asw/crk.c against the assembly it replaced (crk.a66).

The gates (lv_ecu_stat bit 9, sched_flags2 bit 14) mostly open; the error
counters (crk_sync_err_byte_1_, crk_sync_err: 0, 1, 2 or random), the debounce
counter around 0 and c_abc_max_crk, crk_lih_act mostly 0; the flag words
random. The DTC record and the near callees of Set_lv_crk_tooth_err run as
they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "aecfcd9"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    mx = rng.getrandbits(8)
    gate = lambda bit: w(rng.getrandbits(16) | (1 << bit) if rng.random() < 0.85 else rng.getrandbits(16))  # noqa: E731
    v = {ram("lv_ecu_stat"): gate(9), ram("sched_flags2"): gate(14),
         ram("abc_crk"): b(rng.choice((0, 1, mx, mx - 1, mx + 1, rng.getrandbits(8)))),
         ram("crk_lih_act"): b(rng.choice((0, 0, 0, 1, rng.getrandbits(8)))),
         ram("crk_sync_err"): w(rng.choice((0, 0, 1, 2, rng.getrandbits(16)))),
         ram("crk_sync_err_byte_1_"): b(rng.choice((0, 0, 1, 2, rng.getrandbits(8)))),
         ram("ctr_seg_cam_lih"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("cam_err_lih"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("crk_tooth_det"): b(rng.choice((0, rng.getrandbits(8)))),
         "cal": {cal("c_abc_max_crk"): b(mx), cal("c_abc_inc_crk"): b(rng.choice((0, 1, rng.getrandbits(8)))),
                 cal("lc_ena_crk_lih"): b(rng.choice((0, 1)))}}
    for n in ("lv_crk_tooth_err", "lv_cam_err", "lv_cam_ad_avl_nvmy_ivvt", "lv_cdn_diag_maf_dif_ch_int",
              "lv_pl"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Set_Abc_Crk_Cam_Err", inputs, returns=(), runs=300),
         Case("Reset_Crk_Sync_Err", inputs, returns=(), runs=100),
         Case("Diag_DTC_Crk", inputs, returns=(), runs=8000),
         Case("Set_lv_crk_tooth_err", inputs, returns=(), runs=2000),
         Case("Dec_Ctr_Seg_Cam_Lih", inputs, returns=(), runs=500),
         Case("Reset_Cam_Diag", inputs, returns=(), runs=200)]
