"""asw/lam/lam_close_2.c against the assembly it replaced (lam_close_2.a66).

p_lam_bank1 points to a RAM buffer (0D600H) with the delay at +24H often
0/1 and the word at +0AH often negative; the stop time t_lam_stop often
0/1, ti_add_wf around the map's maxima; the flag words random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ac5db36"     # last commit with the assembly version

P = 0xD600


def inputs(rng):
    v = {ram("p_lam_bank1"): P.to_bytes(2, "little"),
         P + 0x0A: rng.choice((0x8000, 0xFFFF, 0, 5, rng.getrandbits(16))).to_bytes(2, "little"),
         P + 0x24: rng.choice((0, 1, 2, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("t_lam_stop"): rng.choice((0, 1, 2, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("ti_add_wf"): rng.choice((0, 0x8000, 0x7FFF, rng.randrange(0, 0x800),
                                       -rng.randrange(0, 0x800) & 0xFFFF,
                                       rng.getrandbits(16))).to_bytes(2, "little")}
    for n in ("lv_inh_int_puc_1", "lv_iga_dif_max_er", "lv_err_tps_det", "lv_iga_tra_knk", "lv_pl",
              "lv_cp_set_close", "state_lam_ctl", "state_lam_ctl2", "lv_cdn_diag_maf_dif_ch_int",
              "lv_ch"):
        x = rng.getrandbits(16)
        if n in ("lv_inh_int_puc_1", "lv_iga_dif_max_er", "lv_err_tps_det", "lv_iga_tra_knk", "lv_pl",
                 "lv_ch") and rng.random() < 0.6:
            x &= rng.getrandbits(16) & rng.getrandbits(16)
        v[ram(n)] = x.to_bytes(2, "little")
    if rng.random() < 0.4:
        v["cal"] = {cal("c_lam_n_min"): bytes([rng.getrandbits(8)])}
    return v


TESTS = [Case("CanPurge_Set_Close_3", inputs, returns=(), runs=6000),
         Case("Clr_Lam_Closed_Once", inputs, returns=(), runs=50)]
