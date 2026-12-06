"""asw/comm/comm_pwm3_rst.c and asw/sys/sys_call_rst.c against the
assembly they were split from (comm_pwm3.a66, sys_call.a66).

The handlers, called as interrupts (RETI): the counters, capcom_12 and the
control registers they change random before and compared after; all
registers and MDL/MDH/MDC preserved.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "bf4b466"

ALL = tuple("R%d" % i for i in range(16)) + ("MDL", "MDH", "MDC")
SFRS = ("CC28IC", "CCM7", "XP2IC", "SSCTIC")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    for n in ("ign_cc_mode", "g_fbb2", "capcom_12"):
        v[ram(n)] = rng.choice((0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    for i in range(1, 16):
        v["R%d" % i] = rng.getrandbits(16)
    v.update({"MDL": rng.getrandbits(16), "MDH": rng.getrandbits(16), "MDC": rng.getrandbits(16) & 0xFFEF})
    return v


TESTS = [Case(f, inputs, returns=SFRS, preserves=ALL, interrupt=True, runs=300)
         for f in ("Inc_Dfbb0_bf2", "Inc_Dfbb2_bf8", "Reset_CC28IC_f26", "SetBits_SSCTIC_7aa")]
