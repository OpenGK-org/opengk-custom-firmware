"""asw/tq/tq_req.c against the assembly it replaced (tq_req.a66).

Factors around 8000h, torques that saturate the subtract and the add, the
minimum less the losses around 0; the limits at F744H and F752H equal to,
one off or far from the factors they are compared with, the enabling bits
set or clear.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

FAC_TQ_REQ, FAC_TQ_REQ_CLU, TQ_MAX_CLU, TQ_MIN_CLU = 0xC684, 0xC682, 0xC5F8, 0xCD2E
TQ_LOSS, LV_CH, LV_LAM_FD2C, TQ_F744, FAC_TQ_REQ_DRIV, TQ_F752 = 0xC662, 0xFD20, 0xFD2C, 0xF744, 0xC5DE, 0xF752
EDGES = (0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x7FFE, 0xFFFE)


def word(rng):
    return rng.choice(EDGES) if rng.random() < 0.25 else rng.getrandbits(16)


def near(rng, v):
    return (v + rng.randint(-1, 1)) & 0xFFFF


def clu(rng):
    mn = word(rng)
    return {FAC_TQ_REQ: near(rng, 0x8000) if rng.random() < 0.4 else word(rng),
            TQ_MAX_CLU: word(rng), TQ_MIN_CLU: mn,
            TQ_LOSS: near(rng, mn) if rng.random() < 0.4 else word(rng),
            LV_CH: rng.getrandbits(16)}


def fac(rng):
    drv = word(rng)
    f744 = near(rng, drv) if rng.random() < 0.5 else word(rng)
    f752 = near(rng, rng.choice((drv, f744))) if rng.random() < 0.5 else word(rng)
    return {FAC_TQ_REQ_DRIV: drv, TQ_F744: f744, TQ_F752: f752, LV_LAM_FD2C: rng.getrandbits(16)}


TESTS = [
    Case("Calc_TQ_Req_Clu", clu, returns=(), runs=3000),
    Case("Calc_Fac_TQ_Req", fac, returns=(), runs=3000),
]
