"""asw/ivvt/ivvt_inci.c against the assembly it replaced (ivvt_inci.a66).

The setters' result byte is 0, 1, 2 or random (R12, with a random high
byte); they return the DTC status in USR0. The DTC records run as they are
on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5762138"     # last commit with the assembly version


def inputs(rng):
    v = {"R12": rng.choice((0, 1, 2, 3, 0x100, 0x101, rng.getrandbits(16)))}
    for n in ("lv_diag_trip_avl_ivvt", "lv_can_bus_off_err", "lv_acp_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case("Diag_IVVT_CamDif_Inci", inputs, returns=(), runs=1000)] + \
        [Case(f, inputs, returns=("USR0",), runs=2000)
         for f in ("Diag_DTC_AD_Mec_Ref_IVVT", "Diag_DTC_Tooth_Off_IVVT", "Diag_DTC_Cam_Dif_IVVT")]
