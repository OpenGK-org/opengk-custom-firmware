"""asw/scc/scc_eff.c against the assembly it replaced (scc_eff.a66).

The flag words random, the lc_ switches (calibration bytes) 0/1 at times,
the efficiencies around 8000h, the torques signed with values near each
other; the callees run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e717379"     # last commit with the assembly version

LC = ("lc_eff_scc_sp_man", "lc_ena_eff_scc_bas_man", "lc_ena_fcut_tot_asr", "lc_ena_fcut_tot_fast",
      "lc_ena_fcut_tot_gs", "lc_ena_fcut_tot_n_max", "lc_ena_fcut_tot_tra", "lc_inh_fcut_asr",
      "lc_inh_fcut_fast", "lc_inh_fcut_gs", "lc_inh_fcut_gs_iga", "lc_inh_fcut_n_max", "lc_inh_fcut_tra",
      "lc_tq_scc_ena_man", "lc_tq_scc_inh_man")
WORDS = ("c_eff_scc_bas_man", "c_eff_scc_sp_hys", "c_eff_scc_sp_man", "c_fac_iga_min_teg_iga_bas",
         "c_hys_eff_iga_min_teg")


def w(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, rng.randrange(0x7000, 0x9000),
                       rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {}
    for n in ("eff_scc_bas", "eff_scc_sp", "eff_scc_sp_hys", "eff_scc_bas_ext", "eff_iga_min_teg_prev", "eff_iga_min_teg_dec_2", "eff_iga_min_teg_dec_1",
              "eff_iga_min_teg", "eff_iga_bas_cor", "eff_egr_hom", "eff_lamb_bas_cor", "tqi_ref",
              "tqi_req_fast"):
        v[ram(n)] = w(rng)
    for n in ("lv_lam_fd2c", "lv_asr_req", "lv_asr_act", "lv_fcut_fast", "lv_act_cle_slv_ivvt", "lv_ast",
              "lv_act_aj", "lv_pl"):
        x = rng.getrandbits(16)
        if rng.random() < 0.5:
            x &= rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    c = {}
    for n in LC:
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1))])
    for n in WORDS:
        if rng.random() < 0.3:
            c[cal(n)] = w(rng)
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Reset_Eff_SCC", inputs, returns=(), runs=50),
         Case("Calc_Eff_SCC_Av", inputs, returns=(), runs=500),
         Case("Calc_Eff_SCC_Pattern", inputs, returns=(), runs=8000)]
