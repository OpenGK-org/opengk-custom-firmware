"""asw/diagcp/diagcp_cp_2.c against the assembly it replaced (diagcp_cp_2.a66).

Near functions (CALLA). The arguments (R12-R15) and tot_sum_dtp random
with small and extreme values (the scale's clamps at 0FFFFFFFh/F0000000h
and its sign), the volume inputs random; the maps are the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f806f3a"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 2, 5, 0x7FFF, 0x8000, 0xFFFF, 0x0FFF, 0xF000, 0x1000, 0xEFFF,
                       rng.randrange(0, 0x400), rng.getrandbits(16)))


def inputs(rng):
    v = {"R12": w(rng), "R13": w(rng), "R14": w(rng), "R15": w(rng),
         ram("tot_sum_dtp"): w(rng).to_bytes(2, "little"),
         ram("conf_diagcp_vol"): bytes([rng.choice((0, 1))]),
         ram("cp_vsdiag_lim"): rng.getrandbits(16).to_bytes(2, "little")}
    for n in ("diagcp_vol", "tam"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    for n in ("amp", "cl_mmv_norm_purge_end", "cl_mmv", "maf_cps_dly", "n_eng", "lv_act_diagcps",
              "lv_fcut_fast"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.3:
        c[cal("c_fac_ti_diagcp")] = bytes([rng.getrandbits(8)])
    if rng.random() < 0.3:
        c[cal("c_iv_cp")] = w(rng).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_DiagCP_Dtp", inputs, returns=("R4", "R5"), runs=4000, near=True),
         Case("Calc_DiagCP_Scale", inputs, returns=("R4",), runs=4000, near=True),
         Case("DiagCP_Calc_Vol", inputs, returns=("R4",), runs=3000, near=True),
         Case("Lookup_DiagCP_Vol", inputs, returns=("RL4",), runs=1000, near=True),
         Case("DiagCP_Calc_ClMmv", inputs, returns=(), runs=2000, near=True)]
