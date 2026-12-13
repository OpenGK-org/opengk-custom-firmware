"""asw/imob/imob_dtc.c against the assembly it replaced
(imob_dd506bbbbbbb.a66).

The counters and the answer byte are small or random, the flag words
random; the DTC records and Imob_Cmd_After_Exchange run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5f8d2d2"     # last commit with the assembly version


def inputs(rng):
    v = {ram("ctr_cmd_tries_imob"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("imob_auth_state"): bytes([rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))]),
         ram("ans_err_com_imob"): bytes([rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("smartra_cmd"): bytes([rng.choice((0, 1, 3, 4, 6, rng.getrandbits(8)))])}
    for n in ("lv_fmy_imob", "imob_bw", "smartra_comms_status", "lv_err_com_resp_imob"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Diag_DTC_Imob", 1000), ("SMARTRA_cmd_Arm", 1000), ("SMARTRA_cmd_Arm_2", 500),
          ("Diag_DTC_Imob_D", 4000))]
