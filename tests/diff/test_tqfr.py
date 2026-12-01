"""asw/tqfr.c against the assembly it replaced (asw/tqfr.a66).

The inputs are the RAM variables the functions read (often near the
saturation and comparison edges) and the flag bits; the maps are the
image's calibration. Calc_TQ_Loss_Sum also runs Calc_TQ_Loss_Trans (C
already).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("cp_state", "cl_mmv", "tq_add_cp", "tqfr_st", "tqfr_bas", "tq_loss_add",
         "tq_loss_1", "lv_tq_c672", "n_C93C", "maf_cyl_stk", "tqfr_add",
         "tq_dif_is_ad", "tq_loss_req_clu", "lv_cdn_diag_maf_dif_ch_int", "lv_pl",
         "lv_act_cle_slv_ivvt")
BYTES = ("tco", "tco_st", "toil")
EDGES = (0, 1, 4, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000, 0xC000)


def inputs(rng):
    v = {}
    for n in WORDS:
        w = rng.choice(EDGES) if rng.random() < 0.25 else rng.getrandbits(16)
        v[ram(n)] = w.to_bytes(2, "little")
    for n in BYTES:
        v[ram(n)] = bytes([rng.getrandbits(8)])
    if rng.random() < 0.5:
        v[ram("cp_state")] = (4).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.3:
        c[cal("c_maf_cyl_stk_ref")] = bytes(2)
    elif rng.random() < 0.5:
        c[cal("c_maf_cyl_stk_ref")] = rng.randbytes(2)
    if rng.random() < 0.5:
        c[cal("lc_tq_add_cp_ena")] = bytes([rng.choice((0, 1))])
    for n in ("c_crlc_tq_add_cp", "c_crlc_tq_loss_req_clu"):
        if rng.random() < 0.5:
            c[cal(n)] = rng.randbytes(1)
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TQ_ADD_CP", 2000), ("Reset_sVar1_694", 300), ("Calc_TQ_Loss_Sum", 2000),
          ("Calc_TQ_Loss", 3000), ("Calc_TQ_FR_St", 2000), ("Reset_sVar1_7f6", 300))]
