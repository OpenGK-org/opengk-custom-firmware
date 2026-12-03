"""asw/knk/knk_iga_2.c against the assembly it replaced (knk_iga_2.a66).

The NVM block (diag_f890/f892) is in RAM (page 3, 0D400H; the offset's
bits 14/15 drawn either way, so the restore's linear address meets both
forms): 0F2H bytes at 00EH (the maps and the retard, bytes around 80h)
mostly with their xor_routine sum at 100H (see test_mem_cppwm). The
save's recorded source address (bl_exec_src_ptr) is left out (compiler
issue 36). lv_pl, can_fd58 and conf_ad_rst so the restore runs or resets;
the after-start switch's time and flags around their limits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "52aae27"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    data = bytes(rng.choice((0x7F, 0x80, 0x81, rng.getrandbits(8))) for _ in range(0xF2))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    t = rng.getrandbits(8)
    return {ram("diag_f890"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))),
            ram("diag_f892"): w(3),
            BLK + 0x0E: data + w(s),
            ram("lv_pl"): w(rng.getrandbits(16)), ram("can_fd58"): w(rng.getrandbits(16) & ~4 if rng.random() < 0.8
                                                                   else rng.getrandbits(16)),
            ram("conf_ad_rst"): bytes([rng.choice((0, 0, 1, 2))]),
            ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)),
            ram("t_ast"): w(rng.choice((t, t - 1, t + 1, rng.getrandbits(16)))),
            0xF395: bytes(rng.getrandbits(8) for _ in range(0xF0)),
            "cal": {cal("c_swi_ad_knk"): bytes([rng.choice((0, 0, 1))]), cal("c_t_knk_ad_ast"): bytes([t])}}


M = [(0xE7A4, 0xE7A6)]
TESTS = [Case("Calc_Knk_Ad_Ast", inputs, returns=(), runs=2000),
         Case("Calc_IGA_Ad2_Knk", inputs, returns=(), runs=1500),
         Case("Store_IGA_Knk_Ad_NVM", inputs, returns=(), runs=300, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("Env_IGA_Adj_Knk", inputs, returns=(), runs=200)]
