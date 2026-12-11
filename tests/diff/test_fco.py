"""asw/fco.c against the assembly it replaced (fco.a66).

The injection time counters (0FA28H) are near the accumulator (ahead by
less and more than FFFFh); the remainder near and over 2710000h (pulses
0-5 and more); ti_rfu small or random (a division by it). The maps are
the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "6191cc3"     # last commit with the assembly version


def L(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def inputs(rng):
    acc = rng.getrandbits(32)
    ctr = [acc + rng.choice((0, 1, 0xBFFF, 0xC000, 0xFFFF, 0x10000, rng.randrange(0, 0x20000),
                             rng.getrandbits(32))) for _ in range(2)]
    v = {ram("fco_acc_lo"): L(acc), 0xFA28: L(ctr[0]) + L(ctr[1]),
         ram("fco_rest_lo"): L(rng.choice((0, 0x02700000, 0x02710000, 0x0C350000, rng.getrandbits(32)))),
         ram("ti_rfu"): rng.choice((0, 1, 0x100, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("fco_buf_sel"): bytes([rng.getrandbits(8)]),
         ram("pwl_dly_ctr"): bytes([rng.choice((0, 1, rng.getrandbits(8)))])}
    for n in ("amp", "map_fg_pred"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    if rng.random() < 0.4:
        v["cal"] = {cal("c_fco_fac"): rng.choice((0, 1, 0x8000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")}
    return v


TESTS = [Case(f, inputs, returns=r, runs=n) for f, r, n in
         (("Reset_tco_rest_6ba", (), 50), ("Set_lv_maf_trim", (), 200),
          ("Lookup_Alti_Cor_MMV", ("RL4",), 1000), ("Calc_FCO", (), 6000), ("Calc_TI_RFU", (), 1000))]
