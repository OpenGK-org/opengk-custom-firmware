"""asw/lo/lo_lsh_2.c against the assembly it replaced (lo_lsh_2.a66): the
init with an O2 sensor configured or not, the coolant and air temperatures
random (the firmware's own curves and map), the fast correction delay
calibrated or 0 (written into both images), the event log full or not;
the resets."""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

WR, RD, CONF_LAM, TCO, TIA = 0xF62D, 0xF62C, 0xF996, 0xF4A4, 0xF4AB
C_T_FAST = 0x90345


def inputs(rng):
    w = rng.getrandbits(5)
    r = (w + 1) & 31 if rng.random() < 0.5 else rng.getrandbits(5)
    return {WR: bytes([w]), RD: bytes([r]), CONF_LAM: bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
            TCO: bytes([rng.getrandbits(8)]), TIA: bytes([rng.getrandbits(8)]),
            "cal": {C_T_FAST: bytes([rng.choice((0, rng.getrandbits(8)))])}}


TESTS = [
    Case("Queue_LSH_Down", inputs, returns=(), runs=1000),
    Case("Calc_LSH_Up_Init", inputs, returns=(), runs=2000),
    Case("Calc_LSH_Up_State", inputs, returns=(), runs=200),
    Case("Calc_LSH_Up_PWM", inputs, returns=(), runs=200),
]
