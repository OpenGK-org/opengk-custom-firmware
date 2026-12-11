"""asw/scc/scc_eff_2.c against the assembly it replaced (asw/scc/scc_eff_2.a66).

The history counts are mostly small (as the firmware keeps them) and
sometimes random bytes, so the 1000h multiple both stays under 8000h, reaches
it, and wraps; the valid flag is set or clear.
"""
from difftest import Case

REF = "11357b7"     # last commit with the assembly version

HIST, PREV_STATE_IV, LV_ACT_AJ = 0xC33A, 0xF587, 0xFD30


def inputs(rng):
    small = rng.random() < 0.7
    hist = bytes(rng.randint(0, 5) if small else rng.getrandbits(8) for _ in range(5))
    return {HIST: hist, PREV_STATE_IV: bytes([rng.getrandbits(8)]), LV_ACT_AJ: rng.getrandbits(16)}


TESTS = [
    Case("Calc_Eff_SCC_Upd", inputs, returns=(), runs=3000),
    Case("Reset_Nr_IV_SCC", returns=(), runs=300),
]
