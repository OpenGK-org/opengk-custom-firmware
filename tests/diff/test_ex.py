"""asw/ex.c against the assembly it replaced (ex.a66).

amp, maf_thr and prs_ex are random words with small and large values;
seg_t_mes_bas sits around C000h. The maps are the image's. Calc_Seg_T_Mes's
callees reach the freeze frames: the list at 0C3DBH stays below 60h
entries of the DTC table (see comm_record), and seg_nr is a segment (0-3).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ac5db36"     # last commit with the assembly version


def w(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 0x400), rng.getrandbits(16)))


def inputs(rng):
    v = {ram(n): w(rng).to_bytes(2, "little") for n in ("amp", "maf_thr", "prs_ex")}
    v[ram("seg_t_mes_bas")] = rng.choice((0xBFFF, 0xC000, 0, 1, rng.getrandbits(16))).to_bytes(2, "little")
    v[0xC3DB] = bytes(rng.randrange(0, 0x60) for _ in range(5))
    # the segment number indexes Calc_Mis_Detect_Cond's angle snapshots: a random
    # one stores over the freeze-frame list, whose DTC index then reads the
    # fault memory past RAM, in the bootloader's code mirrored at 0D800H
    v[ram("seg_nr")] = bytes([rng.randrange(4)])
    if rng.random() < 0.5:
        v["cal"] = {cal("c_fac_prs_ex"): w(rng).to_bytes(2, "little")}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_prs_ex", 50), ("Calc_prs_ex_Model", 3000), ("Calc_Seg_T_Mes", 1000),
          ("Set_state_iv", 50))]
