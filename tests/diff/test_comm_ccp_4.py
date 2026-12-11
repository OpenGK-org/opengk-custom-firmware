"""asw/comm/comm_ccp_4.c against the assembly it replaced (comm_ccp_4.a66).

Each function (far), the CCP callees as they are. Check_Threshold_a6580:
R12 at the counter 0C50FH or another RAM byte, the code flash's step
and limit (0A2433H/0A2434H) patched in most runs, the counter around
the limit less the step (both signs of the difference).
The session functions: ccp_engine_flags random, the parser's state
(ccp_parse_state) 0 or 20H in most runs, so the message parsed matters.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a06b3bf"

STEP, LIMIT = 0xA2433, 0xA2434


def flags(rng):
    return {ram("ccp_engine_flags"): rng.getrandbits(16).to_bytes(2, "little"),
            0xC50F: bytes([rng.getrandbits(8)]),
            ram("ccp_parse_state"): rng.choice((0, 0x20, 0x20, rng.getrandbits(16))).to_bytes(2, "little")}


def thd(rng):
    p = rng.choice((0xC50F, 0xC50F, 0xE300 + rng.getrandbits(6)))
    v = {"R12": p}
    s, m = rng.getrandbits(8), rng.getrandbits(8)
    if rng.random() < 0.8:
        v[STEP] = bytes([s])
        v[LIMIT] = bytes([m])
        d = (m - s) & 0xFFFF
        v[p] = bytes([rng.choice((d, d + 1, d - 1, rng.getrandbits(8))) & 0xFF])
    else:
        v[p] = bytes([rng.getrandbits(8)])
    return v


TESTS = [Case("Init_KeyBuf_c508", returns=(), runs=50),
         Case("CCP_Session_Ctl", flags, returns=(), runs=500),
         Case("CCP_Session_Ctl_2", flags, returns=(), runs=1000),
         Case("Check_Threshold_a6580", thd, returns=(), runs=3000),
         Case("CCP_Set_Flags_2", flags, returns=(), runs=1000)]
