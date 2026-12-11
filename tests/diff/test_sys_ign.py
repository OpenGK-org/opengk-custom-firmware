"""asw/sys/sys_ign.c against sys_ign.a66.

Each function (far): T2/T4's control and interrupt registers, the CAPCOM
compares, modes and interrupt controls of CC6, CC7, CC9 and CC27, P2 and
its direction and open-drain registers random before (interrupts are off:
requests stay pending) and compared after; the coil (R12) 0, 1 or
another, the delay (R13) 0, small, around 8000H or random; T1 stopped at
a random count (the compare is T1 + R13). R13-R15 preserved for
EngIgn_DisableOutputs (FuelPump_Out_Init's caller passes them to the
bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4bb93ca"

SFRS = ("T2CON", "T4CON", "T2IC", "T4IC", "CC6", "CC7", "CC6IC", "CC7IC", "CC9IC", "CC27IC", "CCM1", "CCM2",
        "CCM6", "P2", "DP2", "ODP2")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v["T2CON"] &= ~0x0040                                        # T2/T4 stopped
    v["T4CON"] &= ~0x0040
    v.update({"T01CON": 0, "T1": rng.getrandbits(16),
              "R12": rng.choice((0, 1, 0x100, 0x101, rng.getrandbits(16))),
              "R13": rng.choice((0, 1, rng.randint(0, 0x100), 0x7FFF, 0x8000, 0x8001, rng.getrandbits(16))),
              "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    v[ram("smartra_comms_status")] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("igc_on_msk", "td_igc_cut", "ign_dwell_a", "ign_dwell_b", "dbl_igc", "ign_cmp_a", "ign_cmp_b"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    return v


TESTS = [Case("EngIgn_ArmOutputs", inputs, returns=SFRS, runs=300),
         Case("EngIgn_DisableOutputs", inputs, returns=SFRS, preserves=("R13", "R14", "R15"), runs=300),
         Case("Ctl_Ign_Output_CC6", inputs, returns=SFRS, runs=1000),
         Case("Set_Ign_Output_CC6", inputs, returns=SFRS, runs=500)]
