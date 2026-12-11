"""asw/ivvt/ivvt_pwm.c's hold base and measurement step c against ivvt_pwm.a66.

IVVT_MesStep_c: the master structure the intake's (0CADAH) or the
exhaust's (0CBCAH) or another RAM address, the slave the intake's
0CBCAH or not; the structure's bytes random. Calc_IVVT_HPWM_Base: the oil
temperature and the intake's inhibit 0 or random; the axis and table as
calibrated.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a2328fd"


def inputs(rng):
    m = rng.choice((0xCADA, 0xCADA, 0xCBCA, 0xE300))
    return {ram("p_ivvt_cam_m"): m.to_bytes(2, "little"),
            ram("p_ivvt_cam_s"): rng.choice((0xCBCA, 0xCBCA, 0xCADA, rng.getrandbits(16))).to_bytes(2, "little"),
            m: bytes(rng.getrandbits(8) for _ in range(0x6A)),
            ram("toil"): bytes([rng.getrandbits(8)]), ram("t_dly_add_ivvt_in"): bytes([rng.getrandbits(8)]),
            ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt"): bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))])}


TESTS = [Case("IVVT_MesStep_c", inputs, returns=(), runs=2000),
         Case("Calc_IVVT_HPWM_Base", inputs, returns=(), runs=2000)]
