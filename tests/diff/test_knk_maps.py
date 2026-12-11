"""asw/knk/knk_maps.c against the assembly it replaced (knk_maps.a66).

The coolant temperature near the calibrated window; the four adaptation
maps (0F395H, 3CH bytes each) random, with the step random calibration at
times. Store_Knks_Gain_NVM (the NVM block in RAM at 0D400H, the gains
random): its recorded source address (bl_exec_src_ptr) is left out, the C
keeping 5D2H in R6 across the call (compiler issue 53); the sum in the
stack word is compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4e98b67"     # last commit with the assembly version


def inputs(rng):
    v = {ram("tco"): bytes([rng.choice((0, 0x40, 0x60, 0x80, 0xA0, 0xFF, rng.getrandbits(8)))]),
         ram("nvm_blk_off"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("nvm_blk_pag"): rng.getrandbits(16).to_bytes(2, "little")}
    c = {}
    for n in ("c_tco_min_ad2_knk", "c_tco_max_ad2_knk", "c_iga_ad1_inc_knk"):
        if rng.random() < 0.4:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x60, 0x80, 0xFF, rng.getrandbits(8)))])
    if c:
        v["cal"] = c
    return v


BLK = 0xD400


def nvm(rng):
    """the NVM block in RAM (page 3, 0D400H; the offset's bits 14/15 either way), the gains at 5D2H random"""
    return {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
            ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
            BLK + 0x5D2: bytes(rng.getrandbits(8) for _ in range(4))}


TESTS = [Case("Calc_Fac_IGA_Max_Knk", inputs, returns=(), runs=2000),
         Case("Clamp_IGA_Knk_Maps", inputs, returns=(), runs=500),
         Case("Store_Knks_Gain_NVM", nvm, returns=(), runs=300, ram_mask=[(0xE7A4, 0xE7A6)], watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
