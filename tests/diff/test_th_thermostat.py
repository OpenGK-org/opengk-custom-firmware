"""asw/th/th_thermostat.c against the assembly it replaced (th_thermostat.a66).

The temperatures around the calibrated opening and start limits, the
watch times small, large and FFFFh, the percentages and the flag words
random (the state bits often clear); the DTC record runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b02f525"     # last commit with the assembly version

BYTES = ("tco_st", "tia_st", "tco_mes", "tco_sub_byte_1_", "vs", "tia", "tia_min_th_diag", "tco_de_th_diag",
         "tco_de_ini_th_diag", "puc_perc_th_diag", "load_min_perc_th_diag", "vs_min_perc_th_diag",
         "vs_max_perc_th_diag", "tia_de_th_diag")
WORDS = ("t_act_th_diag", "t_puc_th_diag", "t_load_min_th_diag", "t_vs_max_th_diag", "t_vs_min_th_diag",
         "t_tco_de_th_diag", "maf_kgh", "n_C93C")
CALB = ("c_puc_perc_max_th_diag", "c_tco_de_max_th_diag", "c_tco_st_max_th_diag", "c_tco_st_min_th_diag",
        "c_tco_th_open", "c_tco_wup_min_th_diag", "c_tia_de_max_th_diag", "c_tia_st_min_th_diag",
        "c_vs_max_perc_max_th_diag", "c_vs_max_th_diag", "c_vs_min_perc_max_th_diag", "c_vs_min_th_diag")


def b(rng):
    return rng.choice((0, 1, 0x3F, 0x40, 0x41, 0x60, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    v = {ram(n): bytes([b(rng)]) for n in BYTES}
    for n in WORDS:
        v[ram(n)] = rng.choice((0, 1, 2, 100, 0xFFFE, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for n in ("lv_err_pres_mwss", "lv_er_carb_b4", "lv_pl", "obd_sf"):
        x = rng.getrandbits(16)
        if rng.random() < 0.5:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    c = {}
    for n in CALB:
        if rng.random() < 0.3:
            c[cal(n)] = bytes([b(rng)])
    for n in ("c_load_min_th_diag", "c_n_max_th_diag", "c_t_tco_de_th_diag"):
        if rng.random() < 0.3:
            c[cal(n)] = rng.choice((0, 1, 5, 0x1000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Diag_Thermostat", inputs, returns=(), runs=8000),
         Case("Calc_Thermostat_Diag_State", inputs, returns=(), runs=300)]
