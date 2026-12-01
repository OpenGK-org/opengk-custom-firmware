"""asw/evac.c against the assembly it replaced (evac.a66). Both functions
are near (diagcp_st7.a66 calls them with CALLA), so the harness calls them
near too (Case.near).

The tank pressure and the filtered values random or at the edges where the
saturating subtract and multiply clip; the filter factors random (written
into both images); the diagnosis flags (lv_diagcp_cdn_nok bits 4 and 5)
set or clear; the slope's range around c_max_dif_slop_mmv.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

EVAC_MMV, SLOP, SLOP_MMV, SLOP_MAX, SLOP_MIN, SLOP_DIF = 0xCFE6, 0xCFE8, 0xCFEA, 0xCFEC, 0xCFEE, 0xCFF0
SWORD, CDN_NOK, ACT_DIAGCPS = 0xD03A, 0xFD46, 0xFD48
C_MMV_CRLC, C_SLOP_CRLC, C_MAX_DIF = 0x9019B, 0x9019C, 0x90612
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x4000, 0xC000)


def word(rng):
    return rng.choice(EDGES) if rng.random() < 0.3 else rng.getrandbits(16)


def inputs(rng):
    mx = word(rng)
    mn = (mx - rng.randint(0, 0x200)) & 0xFFFF if rng.random() < 0.6 else word(rng)
    nok = rng.getrandbits(16)
    for b in (4, 5):
        nok &= ~(1 << b)
        if rng.random() < 0.6:
            nok |= 1 << b
    return {
        EVAC_MMV: word(rng), SWORD: word(rng), SLOP_MMV: word(rng), SLOP_MAX: mx, SLOP_MIN: mn,
        CDN_NOK: nok, ACT_DIAGCPS: rng.getrandbits(16),
        "cal": {C_MMV_CRLC: bytes([rng.getrandbits(8)]), C_SLOP_CRLC: bytes([rng.getrandbits(8)]),
                C_MAX_DIF: rng.randint(0, 0x300).to_bytes(2, "little")},
    }


TESTS = [
    Case("Calc_DiagCP_Evac_Slop", inputs, returns=(), runs=3000, near=True),
    Case("Reset_uVar1_9b0", inputs, returns=(), runs=1000, near=True),
]
