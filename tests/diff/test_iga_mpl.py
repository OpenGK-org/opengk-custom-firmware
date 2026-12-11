"""asw/iga/iga_mpl.c against the assembly it replaced (asw/iga/iga_mpl.a66).

The inputs are the RAM bytes and words (at the byte and comparison
edges), the flag words and the switches/thresholds; the maps are the
image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("eff_lamb_av", "eff_egr_hom", "eff_scc_av", "maf_tqi_ref", "tqi_sp",
         "eff_iga_sp_1", "eff_iga_sp", "eff_iga_bas_cor",
         "lv_cdn_diag_maf_dif_ch_int", "lv_ecu_stat", "lv_crk_tooth_err", "lv_pl",
         "lv_iga_tra_knk", "lv_err_tps_det", "lv_conf_mis", "eng_state_marker",
         "lv_ast", "lv_act_aj", "lv_dc_rbm", "lv_asr_act")
BYTES = ("ign_mpl_crk_max", "ign_mpl_nr", "mpl_iga_act", "inh_igc", "iga_tra_knk", "g_f38b",
         "n_32", "maf_word_byte_1_", "iga_tra_fac", "tco", "ctr_iga_cycnr_tra_knk", "tia", "iga_sp",
         "iga_dif_sp", "iga_ref_cor")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.choice((0, 1, 7, 8, 0x7F, 0x80, 0x81, 0xFF, rng.getrandbits(8)))])
    c = {}
    for n in ("c_eff_iga_thd_1", "c_eff_iga_thd_aj", "c_eff_iga_thd_is"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 0x1000, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.5:
        c[cal("lc_tq_iga_inh")] = bytes([rng.choice((0, 1))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Reset_ign_mpl_crk_max_c7e", 20), ("Reset_mpl_iga_act_c8a", 50),
          ("Calc_Inh_IGC", 1000), ("Calc_IGA_Tra_Knk", 6000), ("Lookup_IGA_Tra_Fac", 300),
          ("Set_iga_sp_e36", 20), ("Calc_EFF_IGA_SP", 4000))]
