"""asw/sys/sys_output.c against sys_output.a66.

Each function (far): R12 random; the ports, their direction and
open-drain registers, the CAPCOM modes and the interrupt control
registers they change random before (interrupts are off: a request
stays pending) and compared after (the timers are stopped: T8 at a
random count, CC29 takes it).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "44c9207"

SFRS = ("P2", "DP2", "ODP2", "P7", "DP7", "ODP7", "CCM1", "CCM3", "CCM7", "CC5IC", "CC13IC", "CC29IC",
        "CC30IC", "XP2IC", "CC29")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    v = {"R12": rng.getrandbits(16), "T78CON": 0, "T8": rng.getrandbits(16)}
    for n in SFRS:
        v[n] = rng.getrandbits(16)
    for n in ("vs1_div_ctr", "vs1_div", "vs1_rd", "vs2_div_ctr", "vs2_div", "knks_tx_0", "knks_tx_1", "knks_tx_2",
              "knks_tx_3", "knks_tx_4", "ctr_fco_pulse", "vs1_wr"):
        v[ram(n)] = b(rng.getrandbits(8))
    v[ram("sched_flags2")] = rng.getrandbits(16).to_bytes(2, "little")
    v[ram("ssc_req")] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=SFRS, runs=300) for f in
         ("Reset_ODP7_230", "Reset_CC30IC_24e", "Reset_ODP2_262", "Set_Output_CC29", "Reset_CC29IC_2b4",
          "Output_CC5_P2_5_Enable", "Init_Knock_IC_Frame")]
