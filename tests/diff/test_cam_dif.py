"""asw/cam/cam_dif.c against the assembly it replaced (cam_dif.a66): the
IUMPR monitor (see test_noise.py) with its own conditions, and two empty
functions."""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

STATE, RATE, COMP, CDN, OBD_SF = 0xC2EC, 0xCAB8, 0xCF32, 0xCF34, 0xFD88
DIAG, INH = 0xF86E, 0xCBC3


def calc(rng):
    cdn = rng.choice((0, 1, 2, rng.getrandbits(16), rng.getrandbits(8)))
    comp = (8 * cdn + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.6 else rng.getrandbits(16)
    sf = rng.getrandbits(16) | (1 << 13) if rng.random() < 0.85 else rng.getrandbits(16) & ~(1 << 13)
    return {OBD_SF: sf, STATE: bytes([rng.getrandbits(3) if rng.random() < 0.8 else rng.getrandbits(8)]),
            COMP: comp, CDN: cdn, DIAG: rng.getrandbits(16),
            INH: bytes([0 if rng.random() < 0.5 else rng.getrandbits(8)])}


def state(rng):
    return {STATE: bytes([rng.getrandbits(8)]), RATE: rng.getrandbits(16)}


TESTS = [
    Case("Calc_RBM_CamDif_IVVT", calc, returns=(), runs=3000),
    Case("ClrBits_state_rbm_cam_dif_ivvt_in_65e", state, returns=(), runs=300),
    Case("Reset_state_rbm_cam_dif_ivvt_in_654", state, returns=(), runs=300),
    Case("Nop_c1650", state, returns=(), runs=50),
    Case("Nop_c1652", state, returns=(), runs=50),
]
