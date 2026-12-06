"""asw/sys/sys_combustion.c against sys_combustion.a66.

Reset_CC28IC_e22 and Output_CC12_P2_12_Disable: the interrupt control
registers, CCM7/CCM3 and P2 random before (interrupts are off: a request
stays pending) and compared after, and R13-R15 (FuelPump_Out_Init's
caller passes them on into the bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "af02f9a"

SFRS = ("CC28IC", "CC12IC", "CCM7", "CCM3", "P2")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v.update({"R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    return v


TESTS = [Case(f, inputs, returns=SFRS, preserves=("R13", "R14", "R15"), runs=300)
         for f in ("Reset_CC28IC_e22", "Output_CC12_P2_12_Disable")]
