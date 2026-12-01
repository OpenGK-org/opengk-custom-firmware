"""asw/stuck/stuck_toil.c against the assembly it replaced (stuck_toil.a66).

The monitor enabled most of the time; each state bit set or clear; each
excusing flag alone, several, or none; completions / conditions around 8
(where the rate saturates), with no conditions (division by 0) sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN = 0xC272, 0xC97E, 0xCF62, 0xCF64
OBD_SF, PRES, CAM, LAM, CAN = 0xFD88, 0xFD18, 0xFD7A, 0xFD7C, 0xFD84


def flags(rng, bits):
    """a word with each of bits set or clear, the rest random"""
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < 0.3:
            w |= 1 << b
    return w


def calc(rng):
    cdn = rng.choice((0, 1, 2, rng.getrandbits(16), rng.getrandbits(8)))
    comp = (8 * cdn + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.6 else rng.getrandbits(16)
    sf = rng.getrandbits(16) | (1 << 13) if rng.random() < 0.85 else rng.getrandbits(16) & ~(1 << 13)
    return {
        OBD_SF: sf, STATE: bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)]),
        PRES: flags(rng, (13,)), CAM: flags(rng, (12,)), LAM: flags(rng, (0, 1)),
        CAN: flags(rng, (9, 13)), COMP: comp, CDN: cdn,
    }


TESTS = [
    Case("Calc_RBM_TOil_Stuck", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_toil_stuck_37e", lambda rng: {STATE: bytes([rng.getrandbits(8)])},
         returns=(), runs=300),
]
