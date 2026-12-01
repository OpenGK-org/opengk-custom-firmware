"""asw/alti.c against the assembly it replaced (alti.a66).

The ambient pressure and the MAF signal random or around the values where
the halved quotient passes FFh, the altitude factor 0 (a division by 0)
sometimes. tmp32_lo, where both leave the quotient, is in the compared RAM.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

AMP_AD, MAF_FAC, MAF_WORD, MAF_ALTI_COR, TMP32_LO = 0xF728, 0xC320, 0xCC2A, 0xC321, 0xF6F2


def fac(rng):
    # amp_ad * 100H / 2FADH / 2 around FFh: amp_ad around 2FADH * 2
    a = (0x5F5A + rng.randint(-0x80, 0x80)) & 0xFFFF if rng.random() < 0.5 else rng.getrandbits(16)
    return {AMP_AD: a}


def cor(rng):
    f = rng.choice((0, 1, 2, rng.getrandbits(8)))
    m = (f * 0x1FE + rng.randint(-4, 4)) & 0xFFFF if rng.random() < 0.5 else rng.getrandbits(16)
    return {MAF_FAC: bytes([f]), MAF_WORD: m}


TESTS = [
    Case("Calc_maf_fac_alti_mmv", fac, returns=(), runs=2000),
    Case("Calc_MAF_Alti_Cor", cor, returns=(), runs=2000),
]
