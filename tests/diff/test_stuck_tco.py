"""asw/stuck/stuck_tco.c against the assembly it replaced (stuck_tco.a66).

The monitor enabled most of the time; each state bit set or clear; the
flags the conditions test, each alone, several or none; completions /
conditions around 8 (where the rate saturates), no conditions (a division
by 0) sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xc353, 0xcdca, 0xcf44, 0xcf46, 0xFD88
FLAGS = {0xfd34: (9, 12, 14, 15), 0xfd7a: (12, 14), 0xfd7c: (0, 1), 0xfd18: (14,), 0xfd52: (4,)}     # flag word: bits the conditions test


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
    Case("Calc_RBM_TCO_Stuck", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_tco_stuck_054", state, returns=(), runs=300),
    Case("Reset_state_rbm_tco_stuck_04a", state, returns=(), runs=300),
    Case("Set_lv_n_max_isa_err_c903", calc, returns=(), runs=1000),
]
