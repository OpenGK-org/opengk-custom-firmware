"""asw/sys/sys_capture.c against sys_capture.a66.

EngCrank_ArmTimingCapture and EngCrank_StopTimingCapture: the timer,
CAPCOM and interrupt control registers random before (interrupts are off:
requests stay pending) and compared after, but for the counts of the
timers Arm starts (T0, T5, T7: they count the instructions to the end);
crk_err_lih_req 0 or not, the flags random. The trap 60H Arm raises runs
Trap_Crank_Restart, which leaves a code address (L_A7370 or L_A7A3A)
in its bank's R4 at 0FBF2H: masked, as that code moves (so the trap itself
isn't seen). R13-R15 preserved
for Stop (Stop_All_Outputs's caller passes them to the bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a381c75"

SFRS = ("CCM3", "CCM6", "CC24", "CC24IC", "T5CON", "T6CON", "T5IC", "T6IC", "CC14IC", "CC15IC", "CRIC",
        "T01CON", "T78CON", "PECC7")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v["T01CON"] &= ~0x4040                                       # T0/T1 stopped until Arm starts T0
    v["T78CON"] &= ~0x4040
    v["T5CON"] &= ~0x0040
    v["T6CON"] &= ~0x0040
    v["PECC7"] = 0
    for n in ("ccp_engine_flags", "lv_err_com_resp_imob", "seg_period_lo", "seg_period_hi", "crk_start_dly",
              "seg_period_t5", "crk_cam_pat_seg1", "seg_t_mes_bas", "cam_1_edge_ctr", "SRCP7_FCFC", "DSTP7_FCFE"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("stop_eng", "first_vld_tooth", "run_eng", "syn_eng", "crk_tooth_det", "crk_lih_act",
              "tooth_nr_cam", "crk_vld_tooth_n", "ctr_cam_edge_lih", "cam_err_lih"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    v[ram("crk_err_lih_req")] = bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))])
    v.update({"R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    v["cal"] = {cal("c_crk_vld_tooth"): bytes([rng.getrandbits(8)]), 0x906E2: w(rng.getrandbits(16))}
    return v


def running(rng):
    """Stop: T1 may run (T0 stopped: with the others running, requests
    raised between the clears and the stops would depend on timing)"""
    v = inputs(rng)
    v["T01CON"] |= rng.getrandbits(1) << 14
    return v


TESTS = [Case("EngCrank_ArmTimingCapture", inputs, returns=SFRS, ram_mask=[(0xFBF2, 0xFBF4)], runs=500),
         Case("EngCrank_StopTimingCapture", running, returns=SFRS, preserves=("R13", "R14", "R15"), runs=500)]
