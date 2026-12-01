"""asw/plaus/plaus_vls.c against the assembly it replaced (plaus_vls.a66).

The monitor enabled most of the time; each state bit set or clear; the
flags the conditions test, each alone, several or none; completions /
conditions around 8 (where the rate saturates), no conditions (a division
by 0) sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xc3b0, 0xd03e, 0xcf26, 0xcf28, 0xFD88
FLAGS = {0xf864: (4,), 0xfd3e: (5,), 0xfd80: (0, 1, 2, 3), 0xfd7c: (3, 11), 0xfd1e: (4,)}     # flag word: bits the conditions test


def word(rng, bits):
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
    v = {OBD_SF: sf, STATE: bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)]),
         COMP: comp, CDN: cdn}
    for a, bits in FLAGS.items():
        v[a] = word(rng, bits)
    return v


def state(rng):
    return {STATE: bytes([rng.getrandbits(8)]), RATE: rng.getrandbits(16)}


TESTS = [
    Case("Calc_RBM_VLS_Up_Plaus", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_vls_up_plaus_5b2", state, returns=(), runs=300),
    Case("Reset_state_rbm_vls_up_plaus_50e", state, returns=(), runs=300),
]
