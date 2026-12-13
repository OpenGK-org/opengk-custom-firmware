"""asw/tqi/tqi_tq.c against the assembly it replaced (asw/tqi/tqi_tq.a66).

The inputs are the torque words (near the saturation and comparison
edges), the efficiencies, the flag words and the reserve thresholds and
switches; the maps are the image's. Calc_TQ_Add_Coord's R4 counts (its
caller reads RH4).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("eff_iga_bas_cor", "tqi_req_tra_slow", "eff_iga_min", "tq_dif_add_is_tol", "tqi_max",
         "n_eng", "tq_add_req_ch_ext", "tq_add_ch", "eff_iga_min_teg", "tq_add_is_bol", "tq_add_tra",
         "tq_add_ext", "tq_add_cp", "tq_add_acc", "tq_add_pste", "tq_add_heat_acc",
         "tq_add_trans", "tqi_bas_max", "tq_loss", "tq_req_dif_tra",
         "lv_act_cle_slv_ivvt", "lv_fcut_fast", "lv_ast")
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000, 0x100)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.2 else rng.getrandbits(rng.choice((10, 14, 16)))
        v[ram(n)] = w.to_bytes(2, "little")
    v[ram("n_32")] = bytes([rng.getrandbits(8)])
    c = {}
    for n in ("c_tq_add_hys", "c_tq_add_hys_cru", "c_tq_add_min", "c_tq_add_min_ch",
              "c_tq_add_min_cru"):
        if rng.random() < 0.5:
            c[cal(n)] = rng.choice((0, 1, 0x7FFF, 0x8000, rng.getrandbits(12), rng.getrandbits(16))).to_bytes(2, "little")
    for n in ("lc_inh_tq_add", "lc_inh_tq_add_ch"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_TQ_Add_Coord", inputs, returns=("R4",), runs=6000),
         Case("Calc_TQ_Add_Tra", inputs, returns=(), runs=2000)]
