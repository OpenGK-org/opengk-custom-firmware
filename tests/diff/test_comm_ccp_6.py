"""CCP_DAQ_Security and CCP_Prog_State (asw/comm/comm_ccp_2.c) and
CCP_GetSeed_0x12 (comm_seed.c) against comm_ccp_2.a66 and comm_seed.a66.

CCP_DAQ_Security: the descriptors at 6378H as calibrated, the tables at
0E16CH/0E18AH random. CCP_Prog_State: 0C512H random. CCP_GetSeed_0x12:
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
    return {0xE16C: rnd(rng, 0x40), ram("ccp_daq_active_mask"): rnd(rng, 2), ram("ccp_security_state"): rnd(rng, 2)}


def prog(rng):
    return {0xC512: rnd(rng, 8), ram("ccp_prog_state_D798"): rnd(rng, 2)}


def seed(rng):
    cmd = bytearray(rnd(rng, 16))
    cmd[2:4] = (0xE320).to_bytes(2, "little")
    desc = bytearray(rnd(rng, 8))
    desc[4:6] = (0xE340).to_bytes(2, "little")
    return {"R12": 0xE300, 0xE300: bytes(cmd), 0xE320: bytes(desc), 0xE340: rnd(rng, 16)}


TESTS = [Case("CCP_DAQ_Security", daq, returns=(), runs=100),
         Case("CCP_Prog_State", prog, returns=(), runs=100),
         Case("CCP_GetSeed_0x12", seed, returns=("RL4",), runs=500)]
