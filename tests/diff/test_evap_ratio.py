"""asw/evap/evap_ratio.c against the assembly it replaced (asw/evap/evap_ratio.a66).

Inputs are biased so each condition of Calc_Evap_RBM_Cond fails in some runs
and all of them hold in others: the temperatures around their calibrated
limits, the time after start around its threshold, the hysteresis sum around
the coolant temperature (and saturating at FFh), the two flags set or clear.
"""
from difftest import Case

REF = "11357b7"     # last commit with the assembly version

TAM, TAM_ST, TCO_ST, T_AST = 0xF384, 0xC391, 0xF4A8, 0xCFC0
LV_RATIO2, LV_CDN, LV_DIAGCP, LV_ACT_DIAGCPS = 0xFD44, 0xFD50, 0xFD46, 0xFD48
C_TAM_MAX, C_TAM_MIN, C_TAM_HYS = 0x90361, 0x90364, 0x90367
C_TCO_MAX, C_TCO_MIN, C_T_AST = 0x90396, 0x9039A, 0x906C8


def near(rng, v, d, lo=0, hi=0xFF):
    return max(lo, min(hi, v + rng.randint(-d, d)))


def limits(rng):
    a, b = rng.getrandbits(8), rng.getrandbits(8)
    return (min(a, b), max(a, b)) if rng.random() < 0.9 else (max(a, b), min(a, b))


def inputs(rng):
    tam_min, tam_max = limits(rng)
    tco_min, tco_max = limits(rng)
    t_lim = rng.getrandbits(16) if rng.random() < 0.2 else rng.randint(0, 50)
    tco = near(rng, rng.choice((tco_min, tco_max)), 3) if rng.random() < 0.5 else rng.randint(tco_min, max(tco_min, tco_max))
    tam_st = rng.getrandbits(8)
    hys = near(rng, tco - tam_st, 2) & 0xFF if rng.random() < 0.6 else rng.getrandbits(8)
    flags = rng.getrandbits(16)
    if rng.random() < 0.7:
        flags &= ~(1 << 14)
    cdn = rng.getrandbits(16)
    if rng.random() < 0.8:
        cdn &= ~(1 << 11)
    return {
        TAM: bytes([near(rng, rng.choice((tam_min, tam_max)), 2)]),
        TAM_ST: bytes([tam_st]),
        TCO_ST: bytes([tco]),
        T_AST: near(rng, t_lim, 2, 0, 0xFFFF),
        LV_RATIO2: flags, LV_CDN: cdn,
        "cal": {C_TAM_MIN: bytes([tam_min]), C_TAM_MAX: bytes([tam_max]),
                C_TCO_MIN: bytes([tco_min]), C_TCO_MAX: bytes([tco_max]),
                C_TAM_HYS: bytes([hys]), C_T_AST: t_lim.to_bytes(2, "little")},
    }


TESTS = [
    Case("Calc_Evap_RBM_Cond", inputs, returns=(), runs=3000),
    Case("Reset_lv_err_maf_tps_ratio_2_24e", returns=(), runs=300),
]
