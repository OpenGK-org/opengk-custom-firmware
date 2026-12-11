"""asw/sw/sw_pump_2.c against the assembly it replaced (sw_pump_2.a66).

The run-on timer is often 0, the gates random; the callees run as they are.
idx_cp_prs_ring is 0-15, as the firmware keeps it: DiagCP_Acq_Dtp (reached
through EngState_TrailThrottle) walks its 16-entry ring until the index,
and never gets to one from 16 on. fmy_f_anz (the freeze-frame count) is
0-5, as the firmware keeps it: Calc_Fmy_Count loops over it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5f8d2d2"     # last commit with the assembly version


def inputs(rng):
    return {ram("tmr_efp"): rng.choice((0, 0, 1, rng.getrandbits(16))).to_bytes(2, "little"),
            ram("imob_learn_act"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
            ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)]),
            ram("state_out_fault"): rng.getrandbits(16).to_bytes(2, "little"),
            ram("lv_ecu_stat"): 0,
            ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]),
            ram("fmy_f_anz"): bytes([rng.randrange(6)])}


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("FuelPump_Out_1", 300), ("FuelPump_Out_2", 1000), ("FuelCut_TrailThrottle", 1000),
          ("FuelPump_Out_3", 1000), ("FuelPump_Out_4", 1000), ("Set_FuelPump_RunOn", 50),
          ("FuelPump_Out_5", 1000))]
