"""asw/is/is_s5b2.c against the assembly it replaced (is_s5b2.a66).

The NVM block (diag_f890/f892) is in RAM (page 3, 0D400H): 12h bytes at
5B2H and at 5C4H mostly their xor_routine sum (see test_mem_cppwm).
NVM_Save_s5b2's recorded source address (bl_exec_src_ptr) is left out
(compiler issue 36). The idle speeds are random with limits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "26a80ed"     # last commit with the assembly version

BLK = 0xD400


def w(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 0x400), rng.getrandbits(16))).to_bytes(2, "little")


def inputs(rng):
    v = {ram("diag_f890"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("diag_f892"): (3).to_bytes(2, "little"),
         ram("conf_ad_rst"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         ram("n_sp_is"): w(rng), ram("n_dif_mmv"): w(rng)}
    data = bytes(rng.getrandbits(8) for _ in range(0x12))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x5B2] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "can_fd58", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    if rng.random() < 0.4:
        c[cal("c_n_dif_max_is")] = w(rng)
    if rng.random() < 0.4:
        c[cal("c_n_dif_fac")] = bytes([rng.getrandbits(8)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Calc_N_SP_IS_MAX", inputs, returns=(), runs=3000),
         Case("NVM_Save_s5b2", inputs, returns=(), runs=300, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("Restore_TQ_Dif_IS_Ad", inputs, returns=(), runs=3000)]
