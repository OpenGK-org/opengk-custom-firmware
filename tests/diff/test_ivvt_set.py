"""asw/ivvt/ivvt_set.c against the assembly it was split from (ivvt_cam.a66).

p_ivvt_cam_m the bank's record (0CADAH) in half the runs, else another
RAM address; lv_cam_ad_di_ivvt random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e2f041"     # last commit with these in ivvt_cam.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    return {ram("p_ivvt_cam_m"): w(rng.choice((0xCADA, 0xCADA, 0xCADC, 0xE200))),
            ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16))}


TESTS = [Case("SetBits_lv_cam_ad_di_ivvt_066", inputs, returns=(), runs=100),
         Case("IVVT_Set_RamPtr_3", inputs, returns=(), runs=300)]
