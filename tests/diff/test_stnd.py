"""asw/stnd.c against the assembly it replaced (stnd.a66).

The inputs near the calibrated windows, the ratios and efficiencies
random with small and large values (divisions by small ones); the NVM
block (diag_f890/f892) in RAM (page 3, 0D400H) with the word at 5D8H and
mostly its xor_routine sum at 5DAH (see test_mem_cppwm). NVM_Save_s5d8's
recorded source address (bl_exec_src_ptr) is left out (compiler issue
36).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "6fd55af"     # last commit with the assembly version

BLK = 0xD400


def b(rng):
    return rng.choice((0, 1, 0x20, 0x40, 0x60, 0x80, 0xC0, 0xFF, rng.getrandbits(8)))


def w(rng):
    return rng.choice((0, 1, 0x80, 0x100, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {ram("diag_f890"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("diag_f892"): (3).to_bytes(2, "little"),
         ram("conf_ad_rst"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}
    data = rng.getrandbits(16).to_bytes(2, "little")
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x5D8] = data + s.to_bytes(2, "little")
    for n in ("tco", "n_32", "maf_hb", "tia", "iga_ref", "iga_bas", "ratio_tqi_bas_max_stnd_1"):
        v[ram(n)] = bytes([b(rng)])
    for n in ("amp", "eff_iga_bas_cor", "ratio_tqi_bas_max_stnd_2"):
        v[ram(n)] = w(rng)
    for n in ("lv_cdn_diag_maf_dif_ch_int", "lv_pl", "can_fd58"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_maf_max_ratio_tqi_bas_max_stnd", "c_maf_min_ratio_tqi_bas_max_stnd",
              "c_n_max_ratio_tqi_bas_max_stnd", "c_n_min_ratio_tqi_bas_max_stnd",
              "c_ratio_tqi_bas_max_stnd_max", "c_ratio_tqi_bas_max_stnd_min",
              "c_tco_min_ratio_tqi_bas_max_stnd", "c_tia_ratio_tqi_bas_max_stnd"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([b(rng)])
    for n in ("c_amp_ratio_tqi_bas_max_stnd", "c_crlc_ratio_tqi_bas_max_stnd"):
        if rng.random() < 0.3:
            c[cal(n)] = w(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_Ratio_TQI_Bas_Stnd", inputs, returns=(), runs=6000),
         Case("Calc_Ratio_TQI_Max_Stnd", inputs, returns=(), runs=3000),
         Case("Set_ratio_tqi_bas_max_stnd_2_750", inputs, returns=(), runs=20),
         Case("NVM_Save_s5d8", inputs, returns=(), runs=300, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("Set_tqi_av_ems_7dc", inputs, returns=(), runs=20)]
