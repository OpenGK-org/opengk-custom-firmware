"""asw/sys/sys_outputs.c against sys_outputs.a66.

EngInj_ArmOutputs and EngInj_DisableOutputs: the CAPCOM compares, modes and
interrupt control registers, P2 and its direction and open-drain registers
random before (interrupts are off: requests stay pending) and compared
after; the state and counters random. R13-R15 preserved for Disable
(FuelPump_Out_Init's caller passes them to the bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7a8e899"

SFRS = ("CC0", "CC1", "CC2", "CC3", "CC25", "CC0IC", "CC1IC", "CC2IC", "CC3IC", "CC8IC", "CC25IC",
        "CCM0", "CCM2", "CCM6", "P2", "DP2", "ODP2")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    for n in ("state_mtv", "smartra_comms_status", "ti_wf_cyl0", "ti_wf_cyl1", "ti_wf_cyl2", "ti_wf_cyl3", "inj_pat_bit",
              "inj_pat_act", "ti_dur_cyl0", "ti_dur_cyl1", "ti_dur_cyl2", "ti_dur_cyl3", "fco_sum_hi", "fco_sum2_lo",
              "fco_sum2_hi", "fco_ti_lo", "fco_ti_hi", "fco_sum", "fco_acc_lo", "fco_acc_hi"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("prev_state_iv", "inj_arm_mask", "inj_ic_cyl0", "inj_ic_cyl1", "inj_ic_cyl2", "inj_ic_cyl3"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    v.update({"R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    return v


TESTS = [Case("EngInj_ArmOutputs", inputs, returns=SFRS, runs=300),
         Case("EngInj_DisableOutputs", inputs, returns=SFRS, preserves=("R13", "R14", "R15"), runs=300)]
