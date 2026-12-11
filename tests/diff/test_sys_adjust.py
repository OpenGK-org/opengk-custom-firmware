"""asw/sys/sys_adjust.c against sys_adjust.a66.

IVVT_Hold_Adjust, IVVT_Hold_Adjust_2 and Reset_Dfba4_e0a: the ports,
their direction and open-drain registers, the PWM module's periods,
duties and control, the CAPCOM modes, compares and interrupt control
registers random before (interrupts are off: a request stays pending)
and compared after; T1 and T8 stopped at random counts (the compares take them). The
PWM timers PT0-PT3 aren't compared: the module starts them and they
count the instructions to the end of the call; PWMCON0's run and request
bits start clear, so its other bits compare.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "258f8f6"

SFRS = ("P2", "DP2", "ODP2", "P7", "DP7", "ODP7", "P8", "DP8", "ODP8", "PP0", "PP1", "PP2", "PP3",
        "PW0", "PW1", "PW2", "PW3", "PWMCON0", "PWMCON1", "CCM1", "CCM2", "CCM4", "CCM5", "CCM7", "CC4", "CC11",
        "CC21", "CC4IC", "CC11IC", "CC16IC", "CC19IC", "CC21IC", "CC28IC", "PWMIC")
IC = ("CC4IC", "CC11IC", "CC16IC", "CC19IC", "CC21IC", "CC28IC", "PWMIC")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {"T01CON": 0, "T78CON": 0, "T1": rng.getrandbits(16), "T8": rng.getrandbits(16)}
    for n in SFRS:
        v[n] = rng.getrandbits(16)
    v["PWMCON0"] = rng.getrandbits(16) & 0x0FF0                  # the timers stopped, no requests
    v["PWMCON1"] = rng.getrandbits(16)
    for n in ("cps_pwm_base", "cps_pwm_cmp", "maf_pwm_base", "maf_pwm_cmp", "imob_pwm_base", "imob_pwm_cmp",
              "ivvt_hpwm_frq_z", "ivvt_hpwm_div", "dtc_mil_req", "sched_flags2"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("ivvt_hpwm_rdy", "hld_adj_ivvt_in_1"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    return v


TESTS = [Case(f, inputs, returns=SFRS, runs=300) for f in
         ("IVVT_Hold_Adjust", "IVVT_Hold_Adjust_2", "Reset_Dfba4_e0a")]

# FuelPump_Out_Init and CC26INT_Imob_Reset: the calls they make, in order
# (the callees run as they are). T1 runs: the secondary air's diagnosis
# sets capcom_12 bit 14, and the second wait ends after 0BBH counts; the
# bits 13/14 clear or set before.
CALLS = tuple((n,) for n in (
    "Reset_Dfd62_8ca", "Diag_Output_SecAir", "Init_ECU_Ports", "EngInj_DisableOutputs", "EngIgn_DisableOutputs",
    "EngCrank_StopTimingCapture", "IVVT_Hold_Adjust_2", "Output_CC5_P2_5_Enable", "Output_CC12_P2_12_Disable",
    "Reset_CC28IC_e22", "SpinHalt_a3eae", "Reset_CC29IC_2b4", "Reset_ADCIC_4da", "Reset_CC26IC_f38",
    "Reset_CC26IC_f1a", "Set_lv_err_com_resp_imob"))


def init(rng):
    v = inputs(rng)
    c12 = rng.getrandbits(16)
    v[ram("capcom_12")] = w(c12 & ~0x6000 if rng.random() < 0.6 else c12 | 0x2000)
    del v["T01CON"]
    v[ram("state_out_diag")] = w(rng.getrandbits(16))
    return v


def quiet(rng):
    """CC26INT_Imob_Reset turns interrupts on: no request pending"""
    v = inputs(rng)
    for n in IC:
        v[n] &= 0x7F
    return v


TESTS += [Case("FuelPump_Out_Init", init, returns=(), watch=CALLS, runs=200, max_instructions=400_000),
          Case("CC26INT_Imob_Reset", quiet, returns=(), watch=CALLS, runs=100)]
