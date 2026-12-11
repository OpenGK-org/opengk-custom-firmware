"""asw/co.c against the assembly it replaced (co.a66).

The NVM block pointer (page offset nvm_blk_off, page nvm_blk_pag) points into
RAM (page 3, the block at 0D400H; the offset's top bits vary, EXTP
ignores them) where the adaptation word is random; the flag words are
random. (A read from a random flash page stops the simulator.)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version

BLK = 0xD400


def inputs(rng):
    v = {}
    off, pag = (BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000)), 3
    v[ram("nvm_blk_off")] = off.to_bytes(2, "little")
    v[ram("nvm_blk_pag")] = pag.to_bytes(2, "little")
    v[BLK + 0x63E] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("lv_conf_mis", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_TI_CO_IS", 2000), ("NVM_Save_s63e", 500), ("Reset_Dc97a_c38", 50))]
