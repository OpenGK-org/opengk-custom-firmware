"""asw/sys/sys_session_chk.c against the assembly it was split from (sys_sub32.a66).

Is_BL_Prog_Session: bl_prog_session_state 0-5 or random; RL4.
Sub32_8: R12:R13 082000H, near it or random; RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "04ca09d"


def state(rng):
    return {ram("bl_prog_session_state"): bytes([rng.choice((0, 1, 2, 3, 4, 5, rng.getrandbits(8)))])}


def addr(rng):
    a = rng.choice((0x82000, 0x82000, 0x82001, 0x81FFF, 0x92000, 0x2000, rng.getrandbits(32)))
    return {"R12": a & 0xFFFF, "R13": a >> 16}


TESTS = [Case("Is_BL_Prog_Session", state, returns=("RL4",), runs=300),
         Case("Sub32_8", addr, returns=("RL4",), runs=300)]
