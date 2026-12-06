"""asw/sys/sys_s0_rst.c against the assembly it was split from (sys_s0.a66).

The three serial-port handlers, called as interrupts (RETI): their
interrupt control registers and the CAN scheduler flags random (the
request bits set or not), the control registers compared after; all
registers and MDL/MDH/MDC preserved (a handler may touch none).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d3b4723"

ALL = tuple("R%d" % i for i in range(16)) + ("MDL", "MDH", "MDC")
SFRS = ("S0TIC", "S0TBIC", "S0EIC")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    for n in ("can_sched_flags0", "can_sched_flags1", "can_sched_flags2"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for i in range(1, 16):
        v["R%d" % i] = rng.getrandbits(16)
    return v


TESTS = [Case(f, inputs, returns=SFRS, preserves=ALL, interrupt=True, runs=300)
         for f in ("Reset_S0TIC_e34", "Reset_S0TBIC_e40", "Reset_S0EIC_e4e")]
