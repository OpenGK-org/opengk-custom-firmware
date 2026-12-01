"""asw/tcu/tcu_default.c against the assembly it replaced (tcu_default.a66):
the defaults with tq_stnd random (the scaled torque saturates at 7FFFh),
the calibration byte at 9014AH 2, 3 or other (written into both images).
"""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version
LV_MAF_9014A = 0x9014A


def tq(rng):
    return {ram("tq_stnd"): bytes([rng.getrandbits(8)])}


def upd(rng):
    return {"cal": {LV_MAF_9014A: bytes([rng.choice((2, 3, 0, 1, 4, rng.getrandbits(8)))])}}


TESTS = [
    Case("CAN1_SetDefault_TcuSignals", tq, returns=(), runs=1000),
    Case("CAN1_SetDefault_TcsSignals", tq, returns=(), runs=1000),
    Case("CAN1_SetDefault_WheelSpeeds", returns=(), runs=100),
    Case("Calc_MAF_Dif_CH_Upd", upd, returns=(), runs=500),
]
