"""asw/comm/comm_adapt_reset.c against the assembly it replaced (int.a66).

The dispatcher with every identifier 50h-5Ch and random ones (every
caller zero-extends it), the session bit (lv_ecu_stat bit 9) set in most
runs, the idle/closed-loop bits, lv_pl bit 0, lv_conf_mis bit 2 and
conf_lam set or clear; RL4 (the response code) compared. The arms alone
aren't called: in the assembly they end in the dispatcher's tail.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "02598d4"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    return {"R12": rng.choice(tuple(range(0x50, 0x5D)) + (0x4F, 0x5D, rng.getrandbits(8))),
            ram("lv_ecu_stat"): w(rng.getrandbits(16) | (0x200 if rng.random() < 0.8 else 0)),
            ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & rng.choice((0xFFFF, ~0x800, ~0x4000, ~0x4800))),
            ram("lv_pl"): w(rng.getrandbits(16)), ram("lv_conf_mis"): w(rng.getrandbits(16)),
            ram("conf_lam"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}


TESTS = [Case("KWP_io_adaptive_values_adjustment", inputs, returns=("RL4",), runs=6000)]
