"""asw/th/th_det.c against the assembly it replaced (th_det.a66).

The monitor enabled most of the time; each state bit set or clear; the
flags the conditions test, each alone, several or none; completions /
conditions around 8 (where the rate saturates), no conditions (a division
by 0) sometimes.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xc258, 0xc96a, 0xcf50, 0xcf52, 0xFD88
FLAGS = {0xFD18: (7,), 0xFD1E: (15,)}     # flag word: bits the conditions test
TCO, C_TCO_TH_OPEN, DIAG_F97E, WR, RD = 0xF77F, 0x903A2, 0xF97E, 0xF62D, 0xF62C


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
    o = rng.getrandbits(8)
    v[TCO] = bytes([(o + rng.randint(-1, 1)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)])
    v["cal"] = {C_TCO_TH_OPEN: bytes([o])}
    return v


def state(rng):
    return {STATE: bytes([rng.getrandbits(8)]), RATE: rng.getrandbits(16)}


TESTS = [
    Case("Calc_RBM_Th_Det", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_th_det_750", state, returns=(), runs=300),
    Case("Reset_state_rbm_th_det_746", state, returns=(), runs=300),
    Case("Start_Tmr_Thermostat", state, returns=(), runs=100),
    Case("Queue_Diag_Thermostat", lambda rng: {WR: bytes([rng.getrandbits(5)]), RD: bytes([rng.getrandbits(5)])} if rng.random() < 0.5 else {WR: bytes([w := rng.getrandbits(5)]), RD: bytes([(w + 1) & 31])}, returns=(), runs=1000),
]
