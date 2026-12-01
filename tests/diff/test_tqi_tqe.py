"""asw/tqi/tqi_tqe.c against the assembly it replaced (asw/tqi/tqi_tqe.a66).

The inputs are the torque and efficiency words (near the saturation and
comparison edges), n_grd, the flag words and the bands and switches; the
maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("tqi_bas", "tq_add_req_act_fil_ch", "tqi_req_fast", "tq_dif_p_d_fast_is", "tq_dif_aj",
         "tqi_add_act", "tqi_req_tra", "tqi_req_slow", "tq_dif_p_d_slow_is", "eff_tot_bas_slow",
         "tqi_min_pu", "eff_iga_av", "eff_scc_av", "eff_lamb_av", "tqi_ref", "tq_loss",
         "maf_word", "eff_lamb_bas_cor", "eff_scc_bas", "eff_iga_bas_cor", "eff_egr_hom",
         "eff_lamb_sp_bas", "eff_iga_min", "eff_iga_bas_cor_knk_fil",
         "lv_ast", "lv_cdn_diag_maf_dif_ch_int", "lv_act_cle_slv_ivvt", "lv_asr_act")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000)
CAL_W = ("c_tq_dif_1", "c_tq_dif_2", "c_tq_dif_hys_1", "c_tq_dif_hys_2", "c_tq_dif_hys_is_1",
         "c_tq_dif_hys_is_2", "c_tq_dif_is_1", "c_tq_dif_is_2", "c_tqi_sp_man")
CAL_B = ("c_fac_tqe", "lc_mod_eff_av", "lc_tq_intv_ena_as", "lc_tq_intv_inh_as",
         "lc_tqi_sp_man_act")


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(rng.choice((8, 12, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    v[ram("n_32")] = bytes([rng.getrandbits(8)])
    v[ram("n_grd")] = bytes([rng.choice((0, 1, 0x7F, 0x80, 0xFF, rng.getrandbits(8)))])
    c = {}
    for n in CAL_W:
        if rng.random() < 0.5:
            w = rng.choice((0, 0x7FFF, 0x8000, rng.getrandbits(8), -rng.getrandbits(8) & 0xFFFF,
                            rng.getrandbits(16)))
            c[cal(n)] = w.to_bytes(2, "little")
    for n in CAL_B:
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TQI_Sp", 6000), ("Calc_TQE", 2000), ("Set_eff_tot_bas_21e", 20),
          ("Calc_TQI_Ref_Bas", 2000))]
