"""asw/lo/lo_lsh_up_pwm.c against the assembly it replaced (lo_f0b6b24.a66).

The heater duty with the voltages random, equal or near each other (the
ratio saturates), the calibrated factor and offset random (written into
both images), Set_LSH_Up_PWM called near (Case.near) as lsh_dur.a66 calls
it; the event log with its ring full or not; the delay counter 0, 1 or
random.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

V_EFC, VB, LSHPWM, G_F9C6 = 0xC91A, 0xF574, 0xC918, 0xF9C6
WR, RD, G_C247 = 0xF62D, 0xF62C, 0xC247
C_FAC, C_OFS = 0x901BB, 0x9009C


def pwm(rng):
    vb = rng.getrandbits(8)
    v = (vb + rng.randint(-3, 3)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)
    return {V_EFC: bytes([v]), VB: bytes([vb]),
            "cal": {C_FAC: bytes([rng.getrandbits(8)]), C_OFS: bytes([rng.getrandbits(8)])}}


def log(rng):
    w = rng.getrandbits(5)
    r = (w + 1) & 31 if rng.random() < 0.5 else rng.getrandbits(5)
    return {WR: bytes([w]), RD: bytes([r]), G_C247: bytes([rng.choice((0, 1, rng.getrandbits(8)))])}


TESTS = [
    Case("Set_LSH_Up_PWM", pwm, returns=(), runs=3000, near=True),
    Case("Task_LSH_Up_PWM", pwm, returns=(), runs=500),
    Case("Queue_LSH_Up_Loop", log, returns=(), runs=1000),
    Case("Queue_LSH_Up_PWM", log, returns=(), runs=1000),
]
