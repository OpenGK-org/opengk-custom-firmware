"""asw/iga/iga_ext.c against the assembly it replaced (asw/iga/iga_ext.a66).

The inputs are the RAM bytes and words the functions read (often at the
byte edges), the four external retard requests at 0F487H, the flag words
and the two switches; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("lamb_sp", "vo", "cycnr_st_ast", "lv_ast", "lv_ecu_stat", "lv_dur_igc_0_err",
         "lv_amp_ad_rst", "lv_err_tps_det", "lv_diag_trip_avl_ivvt", "lv_ecu_err",
         "abs_def", "lv_cam_err")
BYTES = ("iga_bas", "iga_tra_knk", "iga_bas_temp_cor", "iga_bas_vvt_cor",
         "iga_bas_amp_cor", "iga_dif_min_ext_lim", "iga_ref_cor", "iga_dif_min_teg_bas",
         "gr_mt", "n_32", "maf_word_byte_1_", "tco", "iga_min_tco_cor", "iga_dif_min")
FLAGS = ("lv_ast", "lv_ecu_stat", "lv_dur_igc_0_err", "lv_amp_ad_rst", "lv_err_tps_det",
         "lv_diag_trip_avl_ivvt", "lv_ecu_err", "abs_def", "lv_cam_err")


def inputs(rng):
    v = {}
    for n in WORDS:
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for n in FLAGS:             # mostly clear, so the fault chain gets through
        if rng.random() < 0.5:
            v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16) & rng.getrandbits(16)
                         | 0x0240 * (n == "lv_ast") | 0x0200 * (n == "lv_ecu_stat")).to_bytes(2, "little")
    for n in BYTES:
        b = rng.choice((0, 1, 0x3F, 0x7F, 0x80, 0x81, 0xFE, 0xFF)) if rng.random() < 0.3 else rng.getrandbits(8)
        v[ram(n)] = bytes([b])
    if rng.random() < 0.3:
        v[ram("gr_mt")] = b"\x01"
    v[0xF487] = rng.randbytes(4)
    c = {}
    for n in ("lc_iga_min_ext_lim_man", "lc_iga_min_rel"):
        if rng.random() < 0.6:
            c[cal(n)] = bytes([rng.choice((0, 1))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_iga_bas_cor", 20), ("Calc_IGA_Bas_Cor", 2000), ("Init_IGA_Dif_Min_Ext", 20),
          ("Calc_IGA_Dif_Min_Ext_Lim", 3000), ("Calc_IGA_Bas", 3000), ("Calc_IGA_Min_Tco_Cor", 500),
          ("Calc_IGA_Min", 3000))]
