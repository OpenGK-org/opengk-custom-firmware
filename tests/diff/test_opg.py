"""asw/opg.c against the assembly it replaced (opg.a66).

The start flag and abs_def bit 4 set or clear; the speed, coolant and air
temperatures, ambient pressure and pv_av random (the maps and curves are
the firmware's own), so the factors saturate the products sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

LV_PL, ABS_DEF, N_C93C, TCO, AMP, TIA, PV_AV = 0xFD52, 0xFD4E, 0xC93C, 0xF4A4, 0xCC8A, 0xF4AB, 0xC219
OPG_SP_ST_ISA, OPG_REL_ST = 0xF6DA, 0xF6DC


def flag(rng, bit, p):
    w = rng.getrandbits(16) & ~(1 << bit)
    return w | (1 << bit) if rng.random() < p else w


def inputs(rng):
    return {LV_PL: flag(rng, 4, 0.85), ABS_DEF: flag(rng, 4, 0.5), N_C93C: rng.getrandbits(16),
            TCO: bytes([rng.getrandbits(8)]), AMP: rng.getrandbits(16), TIA: bytes([rng.getrandbits(8)]),
            PV_AV: bytes([rng.getrandbits(8)])}


TESTS = [
    Case("Calc_ISA_Opening_Start", inputs, returns=(), runs=3000),
    Case("Set_opg_sp_st_isa_7dc", returns=(), runs=100),
]
