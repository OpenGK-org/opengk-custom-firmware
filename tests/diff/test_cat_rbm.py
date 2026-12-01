"""asw/cat/cat_rbm.c against the assembly it replaced (cat_rbm.a66): the
IUMPR monitor (see test_noise.py), enabled only with conf_cat_eff 1; bank
1's sum (through p_lam_bank1, pointed at a structure in RAM) around
c_sum_min_cat_diag, the exhaust temperature around c_temp_min_ls_up."""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xC252, 0xC950, 0xCF1A, 0xCF1C, 0xFD88
CONF, P_LAM, BANK, TEG_DYN = 0xF998, 0xC914, 0xC600, 0xCD00
C_SUM_MIN, C_TEMP_MIN = 0x906B2, 0x9077A
FLAGS = {0xFD3E: (3,), 0xFD1E: (4,), 0xFD80: (0, 1, 2, 3), 0xFD7C: (3, 11)}


def word(rng, bits):
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < 0.25:
            w |= 1 << b
    return w


def calc(rng):
    cdn = rng.choice((0, 1, 2, rng.getrandbits(16), rng.getrandbits(8)))
    comp = (8 * cdn + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.6 else rng.getrandbits(16)
    sf = rng.getrandbits(16) | (1 << 13) if rng.random() < 0.85 else rng.getrandbits(16) & ~(1 << 13)
    smin, tmin = rng.getrandbits(16), rng.getrandbits(16)
    v = {OBD_SF: sf, STATE: bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)]),
         COMP: comp, CDN: cdn, CONF: bytes([1 if rng.random() < 0.8 else rng.getrandbits(8)]),
         P_LAM: BANK, BANK + 0x142: (smin + rng.randint(-1, 1)) & 0xFFFF,
         TEG_DYN: (tmin + rng.randint(-1, 1)) & 0xFFFF,
         "cal": {C_SUM_MIN: smin.to_bytes(2, "little"), C_TEMP_MIN: tmin.to_bytes(2, "little")}}
    for a, bits in FLAGS.items():
        v[a] = word(rng, bits)
    return v


def state(rng):
    return {STATE: bytes([rng.getrandbits(8)]), CONF: bytes([rng.choice((0, 1, 2))])}


TESTS = [
    Case("Calc_RBM_Cat_Diag", calc, returns=(), runs=3000),
    Case("Set_RBM_Cat_Diag_State", state, returns=(), runs=300),
    Case("Set_RBM_Cat_Diag_State_2", state, returns=(), runs=300),
]
