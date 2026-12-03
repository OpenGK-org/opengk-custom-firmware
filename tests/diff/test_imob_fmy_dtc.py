"""asw/imob/imob_fmy_dtc.c against the assembly it was split from (imob_fmy.a66).

smartra_tx_len (the error subcode) each value Imob_CommErr_DTC knows and
random ones; smartra_cmd 0, 1, 3, 4, 6 or random; imob_resp_ready 0, 1 or
random; ans_err_com_imob 3 or random; the communication status bits and
the DTC records random. L_BCF10 and L_BCF16 entered as their callers do.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with these in imob_fmy.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    return {ram("smartra_tx_len"): b(rng.choice((1, 2, 3, 4, 0x11, 0x14, 0x17, 0, 5, 0x10, 0x18,
                                                 rng.getrandbits(8)))),
            ram("smartra_cmd"): b(rng.choice((0, 1, 3, 4, 6, 2, 5, rng.getrandbits(8)))),
            ram("imob_resp_ready"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
            ram("ans_err_com_imob"): b(rng.choice((3, rng.getrandbits(8)))),
            ram("smartra_comms_status"): w(rng.getrandbits(16)),
            ram("lv_err_com_resp_imob"): w(rng.getrandbits(16)),
            ram("lv_fmy_imob"): w(rng.getrandbits(16)),
            ram("imob_bw"): w(rng.getrandbits(16))}


TESTS = [Case(fn, inputs, returns=(), runs=r) for fn, r in
         (("Imob_CommErr_DTC", 4000), ("L_BCF10", 1000), ("L_BCF16", 2000),
          ("Reset_lv_fmy_imob_f86", 100), ("Imob_DTC_Fmy", 300))]
