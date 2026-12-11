"""asw/teg/teg_cold.c against the assembly it replaced (teg_cold.a66).

The inputs are the model's words (temperatures, efficiencies, air
masses, often near 7FF0h, 3DE0h and the sign edges), the bytes and the
flag words; the thresholds and coefficients random calibration. The maps
are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("teg_subt_st", "teg_down_subt_st", "int_teg_maf", "teg_cat_up_mdl_1",
         "teg_cat_down_mdl_1", "eff_iga_av", "maf_kgh", "eff_iga_bas", "eff_iga_av_cbk_1",
         "tqi_ref", "lamb_sp_z", "add_teg_cor", "teg_load_idx", "eff_iga_bas_cor",
         "eff_iga_min_add_max", "tqi_add_max", "maf_add_max", "teg_stat_1",
         "lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_maf_puls", "lv_cdn_diag_vs_plaus")
BYTES = ("ctr_cold_st", "tco_st", "lv_teg_coldst", "tia", "fac_teg_min_cor",
         "fac_teg_cat_down_min_cor", "n_32", "maf_word_byte_1_", "vs", "nr_pat_scc_teg_1", "tco",
         "teg_fac_tmp", "fac_int_teg_maf_sa")
EDGES = (0, 1, 0x7FF0, 0x7FF1, 0x3DE0, 0x3DE1, 0x8000, 0xFFFF, 0x0400)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(rng.choice((8, 12, 15, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    if rng.random() < 0.7:      # lv_pl bit 9 set, bit 11 of the condition clear: the model runs
        v[ram("lv_pl")] = (rng.getrandbits(16) | 0x0200).to_bytes(2, "little")
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = (rng.getrandbits(16) & ~0x0800).to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 0x40, 0xC0, 0xFF, rng.getrandbits(8)))])
    c = {}
    for n in ("c_crlc_teg_dec_pu", "c_crlc_teg_dec_puc", "c_crlc_teg_down_dec_pu",
              "c_crlc_teg_down_dec_puc", "c_lamb_teg_stat_max", "c_teg_stat_min",
              "c_temp_cat_puc_inh_hys", "c_temp_cat_puc_inh_thd"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 0x3000, 0x7FF0, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.4:
        c[cal("c_fac_int_teg_maf_sa")] = bytes([rng.getrandbits(8)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_ctr_cold_st_3bc", 20), ("Reset_ctr_cold_st_3c2", 300), ("exhaust_gas_sub", 50),
          ("Calc_TEG_Model", 8000), ("Tail_f0ae180_90e", 200))]
