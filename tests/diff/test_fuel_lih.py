"""asw/fuel/fuel_lih.c against the assembly it replaced (fuel_lih.a66).

The request byte is 0-3 or random, first_vld_tooth often 0, the flags
random; the DTC records run on random RAM with the freeze-frame list
(0C3DBH) below 60h entries of the DTC table (see comm_record).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ac5db36"     # last commit with the assembly version


def inputs(rng):
    v = {ram("state_fuel_req"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("first_vld_tooth"): bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))]),
         ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)]),
         ram("crank_tim_0"): bytes([rng.getrandbits(8)]),
         0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5))}
    for n in ("state_out_fault", "state_out_req", "lv_ecu_err", "lv_cdn_diag_maf_dif_ch_int",
              "lv_iga_dif_max_er"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_FuelPump_Latch_2", 2000), ("Calc_Crank_Err_LIH", 3000), ("Set_Out_FuelReq_4", 2000),
          ("Tail_f0c7b8c_d2c", 200), ("Nop_e5d32", 10), ("Nop_e5d34", 10))]
