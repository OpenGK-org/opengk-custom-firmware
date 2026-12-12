"""asw/sw/sw_pump.c against the assembly it replaced (sw_pump.a66).

The timers are often 0, the request byte 0/1/random, the flags random.
The freeze-frame list (0C3DBH), read by Diag_DTC_Crk's freeze frame,
stays below 60h entries of the DTC table (see comm_record).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "677d150"     # last commit with the assembly version


def inputs(rng):
    v = {ram("tmr_efp"): rng.choice((0, 0, 1, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("state_fuel_req"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("imob_learn_act"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)]),
         0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5))}
    for n in ("state_out_fault", "state_out_req"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Start_Tmr_Max_ECU", 2000), ("Set_FuelPump_Latch", 2000), ("Ctl_FuelPump", 1000),
          ("Call_Init_CC5_Output", 200))]
