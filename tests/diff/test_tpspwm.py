"""asw/tpspwm.c against the assembly it replaced (tpspwm.a66).

Calc_TPS_PWM: each cam error bit, the idle flag, the throttle position at,
one off and far from its calibrated idle output and wide-open limit (both
random, written into both images), the PWM period; the PWM register PW2 is
compared as well as RAM. Calc_TQ_Loss_Trans: the enabling flags, the
firmware's own map, losses that saturate the sums.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

TPS, TPSPWM, LV_CT, LV_CAM_ERR, PP2 = 0xF4B5, 0xF73A, 0xFD0C, 0xFD7A, 0xF03C
ABS_DEF, LV_CDN, TOIL_GB_INTER, N_32 = 0xFD4E, 0xFD50, 0xC333, 0xC24B
TQ_LOSS_TRANS, TQ_LOSS_ACC, TQ_LOSS_ECF, TQ_LOSS_ADD = 0xCD2C, 0xF764, 0xD0A6, 0xCD2A
C_TPS_IS_OUT, C_TPS_WOT = 0x903E6, 0x903F3


def flag(rng, bits, p):
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < p:
            w |= 1 << b
    return w


def pwm(rng):
    out, wot = rng.getrandbits(8), rng.getrandbits(8)
    tps = (rng.choice((out, wot)) + rng.randint(-1, 1)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)
    return {
        LV_CAM_ERR: flag(rng, (0, 1), 0.1), LV_CT: flag(rng, (0,), 0.2), TPS: bytes([tps]),
        PP2: rng.choice((0, 0xFFFF, rng.getrandbits(16))),
        "cal": {C_TPS_IS_OUT: bytes([out]), C_TPS_WOT: bytes([wot])},
    }


def loss(rng):
    edge = lambda: rng.choice((0x7FFF, 0x8000, 0, 0xFFFF)) if rng.random() < 0.3 else rng.getrandbits(16)
    return {
        ABS_DEF: flag(rng, (4,), 0.8), LV_CDN: flag(rng, (11,), 0.15),
        TOIL_GB_INTER: bytes([rng.getrandbits(8)]), N_32: bytes([rng.getrandbits(8)]),
        TQ_LOSS_ACC: edge(), TQ_LOSS_ECF: edge(),
    }


TESTS = [
    Case("Calc_TPS_PWM", pwm, returns=("PW2",), runs=3000),
    Case("Call_Calc_TPS_PWM", pwm, returns=("PW2",), runs=300),
    Case("Calc_TQ_Loss_Trans", loss, returns=(), runs=3000),
]
