"""asw/lo/lo_lsh.c against the assembly it replaced (lo_lsh.a66): the event
log with its ring full or not, the heater start with conf_cat_eff 1 or not,
the resets."""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

WR, RD, CONF_CAT_EFF = 0xF62D, 0xF62C, 0xF998


def inputs(rng):
    w = rng.getrandbits(5)
    r = (w + 1) & 31 if rng.random() < 0.5 else rng.getrandbits(5)
    return {WR: bytes([w]), RD: bytes([r]), CONF_CAT_EFF: bytes([rng.choice((0, 1, 1, 2))])}


TESTS = [
    Case("Queue_LS_Down_ReadyCheck", inputs, returns=(), runs=1000),
    Case("LSH_Down_Heater_Start", inputs, returns=(), runs=1000),
    Case("Calc_LSH_Down_PWM", inputs, returns=(), runs=200),
    Case("Calc_LSH_Down_Ctl", inputs, returns=(), runs=200),
]
