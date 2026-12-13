"""asw/cle.c against the assembly it replaced (asw/cle.a66).

The inputs are the request byte, the counters (near the calibrated limits
and FFh), the timer words and the flag words; the PWM map is the image's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

WORDS = ("t_dly_mes_ivvt", "t_st_cle_slv_ivvt", "lv_cdn_diag_maf_dif_ch_int",
         "lv_diag_trip_avl_ivvt", "lv_act_cle_slv_ivvt", "lv_ecu_stat")
BYTES = ("cle_req_ivvt", "ctr_cyc_cle_slv_ivvt", "ctr_step_cle_slv_ivvt",
         "fac_cor_ivvtpwm", "ivvtpwm_cle_slv")


def inputs(rng):
    v = {}
    for n in WORDS:
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for n in BYTES:
        b = rng.choice((0, 1, 2, 3, 4, 5, 0x10, 0xFE, 0xFF)) if rng.random() < 0.5 else rng.getrandbits(8)
        v[ram(n)] = bytes([b])
    if rng.random() < 0.5:      # the start time close to now
        t = rng.getrandbits(16)
        v[ram("t_dly_mes_ivvt")] = t.to_bytes(2, "little")
        v[ram("t_st_cle_slv_ivvt")] = ((t - rng.randrange(0, 300)) & 0xFFFF).to_bytes(2, "little")
    c = {}
    for n in ("c_ctr_cyc_cle_slv_ivvt", "c_ctr_step_cle_slv_ivvt", "c_t_dly_pwl_cle_slv_ivvt",
              "c_t_dly_st_cle_slv_ivvt"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1, 2, 3, 0x7F, 0x80, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Set_ctr_cyc_cle_slv_ivvt", inputs, returns=(), runs=20),
         Case("IVVT_OCV_CleanSlv", inputs, returns=(), runs=5000),
         Case("Nop_BL_Hook", inputs, returns=(), runs=10)]
