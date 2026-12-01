"""asw/noise.c against the assembly it replaced (noise.a66).

The monitor enabled most of the time; each state bit set or clear; the
flags the conditions test, each alone, several or none; completions /
conditions around 8 (where the rate saturates), no conditions (a division
by 0) sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xc392, 0xd028, 0xcf74, 0xcf76, 0xFD88
FLAGS = {0xfd44: (13,)}     # flag word: bits the conditions test
STATE_DIAGCP = 0xc388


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
    v[STATE_DIAGCP] = bytes([rng.choice((4, 5, 6, 0x0A, 0x0B, 0x0C, rng.getrandbits(8)))])
    return v


def state(rng):
    return {STATE: bytes([rng.getrandbits(8)]), RATE: rng.getrandbits(16)}


TESTS = [
    Case("Calc_RBM_DTP_Noise", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_dtp_noise_2c8", state, returns=(), runs=300),
    Case("Set_state_rbm_dtp_noise_2c2", state, returns=(), runs=300),
]
