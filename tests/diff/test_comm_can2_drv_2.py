"""Can2_Drv_Init and Can2_IL_Init (asw/comm/comm_can2_drv.c) and
Can2_Drv_Transmit (comm_seed.c) against comm_ccp_2.a66 and comm_seed.a66.

Can2_Drv_Init: the descriptors at 6378H as calibrated, the tables at
0E16CH/0E18AH random. Can2_IL_Init: 0C512H random. Can2_Drv_Transmit:
the command at 0E300H pointing (+2) to a descriptor whose +4 is the
response object at 0E340H, the request bytes random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "34035fb"


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def daq(rng):
    return {0xE16C: rnd(rng, 0x40), ram("can2_obj_mask"): rnd(rng, 2), ram("can2_drv_state"): rnd(rng, 2)}


def prog(rng):
    return {0xC512: rnd(rng, 8), ram("can2_il_state"): rnd(rng, 2)}


def seed(rng):
    cmd = bytearray(rnd(rng, 16))
    cmd[2:4] = (0xE320).to_bytes(2, "little")
    desc = bytearray(rnd(rng, 8))
    desc[4:6] = (0xE340).to_bytes(2, "little")
    return {"R12": 0xE300, 0xE300: bytes(cmd), 0xE320: bytes(desc), 0xE340: rnd(rng, 16)}


TESTS = [Case("Can2_Drv_Init", daq, returns=(), runs=100),
         Case("Can2_IL_Init", prog, returns=(), runs=100),
         Case("Can2_Drv_Transmit", seed, returns=("RL4",), runs=500)]
