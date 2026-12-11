"""asw/pwl.c against the assembly it replaced (pwl.a66).

st_isa_pwl is 0-3 or random, the counter and the set points near 0 and
FFFFh, the step (random calibration) small or 0; the flag words random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677d150"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 5, 0xFFFF, 0xFFFE, 0xFFF0, rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {ram("st_isa_pwl"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("pwl_dly_ctr"): bytes([rng.choice((0, 1, 0xFF, rng.getrandbits(8)))]),
         ram("opg_sp_pwl_isa"): w(rng), ram("opg_sp_isa"): w(rng)}
    for n in ("lv_ecu_stat", "lv_cdn_diag_maf_dif_ch_int", "lv_iga_tra_knk"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.7:
        c[cal("c_lgrd_isa_pwl")] = rng.choice((0, 1, 5, 0x100, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.5:
        c[cal("c_t_isa_open_dly")] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_ISA_PWL_State", 3000), ("Set_PWL_State_3", 50), ("Calc_ISA_PWL", 5000))]
