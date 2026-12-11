"""asw/sys/sys_isa.c against the assembly it replaced (sys_isa.a66).

Each function (far). The PWM registers PW0 and PW1 compared after the
call (not RAM), their periods PP0/PP1 (0F038H/0F03AH, ESFRs) 0, 0FFFFH
or random, state_out_req bit 7 in some runs. Calc_ISA_Opening_Sp: the
start, the transition's bits 9-11 in all combinations, the transition's
and the model's openings around each other, the external adjustment,
the codings (lc_opg_isa_man, lc_opg_sp_st_isa) 0 or not, the fault and
emergency flags, the limp-home bit; the maps as they are, but the transition's step map
(ip_opg_sp_lgrd_st_isa, 32 bytes) all 0 in a quarter of the runs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7462d89"

PP0, PP1 = 0xF038, 0xF03A


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pwm(rng):
    return {PP0: w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))), PP1: w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
            ram("state_out_req"): w(rng.getrandbits(16))}


def isa(rng):
    v = pwm(rng)
    m = rng.getrandbits(16)
    t = rng.choice((m, m + 1, m - 1, m + rng.getrandbits(8), m - rng.getrandbits(8), rng.getrandbits(16)))
    v.update({ram("lv_pl"): w(rng.getrandbits(16) & ~rng.choice((0x10, 0x10, 0))),
              ram("lv_iga_tra_knk"): w(rng.getrandbits(16) | rng.choice((0x200, 0x200, 0))),
              ram("opg_sp_mdl_isa"): w(m), ram("opg_sp_tra_st_mdl_isa"): w(t),
              ram("lv_iga_dif_max_er"): w(rng.getrandbits(16) & ~rng.choice((0x4000, 0x4000, 0))),
              ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)), ram("lv_ecu_stat"): w(rng.getrandbits(16)),
              ram("lv_err_tps_det"): w(rng.getrandbits(16)), ram("lv_ct"): w(rng.getrandbits(16)),
              ram("lv_cat_diag_inh_1"): w(rng.getrandbits(16)),
              "cal": {cal("lc_opg_isa_man"): b(rng.choice((0, 0, 0, 1, 2))),
                      cal("lc_opg_sp_st_isa"): b(rng.choice((0, 1))),
                      cal("c_crlc_opg_av_isa"): b(rng.getrandbits(8))}})
    if rng.random() < 0.25:
        v["cal"][cal("ip_opg_sp_lgrd_st_isa")] = bytes(32)        # the transition's step 0
    return v


TESTS = [Case("Reset_ISA", pwm, returns=("PW0", "PW1"), runs=500),
         Case("UpdBits_lv_iga_tra_knk_ce6", returns=(), runs=50),
         Case("Calc_ISA_Opening_Sp", isa, returns=("PW0", "PW1"), runs=8000)]
