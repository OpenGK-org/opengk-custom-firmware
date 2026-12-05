"""asw/comm/comm_can1_init.c against the assembly it was split from (comm_can1.a66).

Calc_TI_AS: the flag words random, the after-start calibration random.
CAN1_Init: the CAN1 controller's registers and objects (0EF00H-0EFFFH)
random before and compared after (Case.memory); the signal defaults as
they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "096e547"


def b(x):
    return bytes([x & 0xFF])


def tias(rng):
    v = {ram(n): rng.getrandbits(16).to_bytes(2, "little")
         for n in ("lv_asr_req", "lv_maf_trim", "lv_conf_mis", "lv_iga_dif_max_er", "cppwm_as")}
    for n in ("ti_as_0_", "ti_as_1_", "ti_as_2_", "ti_as_3_", "soi_as", "inh_iv_as", "inh_iv_mis", "imob_c286",
              "lv_iga_c2ea", "msk_inj_cyl_ok"):
        v[ram(n)] = b(rng.getrandbits(8))
    v["cal"] = {cal(n): b(rng.getrandbits(8)) for n in ("c_ti_as_0", "c_ti_as_1", "c_ti_as_2", "c_ti_as_3",
                                                         "c_soi_as", "c_inh_iv_as")}
    v["cal"][cal("c_cppwm_as")] = rng.getrandbits(16).to_bytes(2, "little")
    return v


def init(rng):
    return {0xEF00: bytes(rng.getrandbits(8) for _ in range(0x100)), ram("tq_stnd"): b(rng.getrandbits(8)),
            "cal": {cal("c_tq_stnd"): b(rng.getrandbits(8))}}


TESTS = [Case("Calc_TI_AS", tias, returns=(), runs=2000),
         Case("CAN1_Init", init, returns=(), runs=200, memory=[(0xEF00, 0xF000)])]
