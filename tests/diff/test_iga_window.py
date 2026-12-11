"""asw/iga/iga_window.c against the assembly it replaced (iga_window.a66).

Check_N_Window gets a 4-byte window in RAM (n high often 0, the bytes
near n_32 and maf_word_byte_1_). Task_IV_Combustion's callees run as they are;
the freeze-frame list (0C3DBH) they read stays below 60h entries of the
"DTC table" at 5230H, past which it reads code that moved (comm_record),
and lv_ecu_stat is 0 (bit 14 starts EEPROM writes through the bootloader,
which the simulator doesn't finish).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version

W = 0xD600


def window(rng):
    n, l = rng.getrandbits(8), rng.getrandbits(8)
    w = [max(0, min(255, x + rng.randrange(-20, 21))) for x in (n, l, n, l)]
    if rng.random() < 0.2:
        w[2] = 0
    return {W: bytes(w), "R12": W, ram("n_32"): bytes([n]), ram("maf_word_byte_1_"): bytes([l])}


def ff_list(rng):
    return {0xC3DB: bytes(rng.randrange(0, 0x60) for _ in range(5)), ram("lv_ecu_stat"): 0}


TESTS = [
    Case("Check_N_Window", window, returns=(), runs=3000),
    Case("Reset_trt_word_40c", returns=(), runs=50),
    Case("Task_IV_Combustion", ff_list, returns=(), runs=1000),
]
