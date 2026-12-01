"""asw/teg/teg_min.c against the assembly it replaced (teg_min.a66).

The enabling flags set or clear; teg_dyn_hys around c_teg_max_iga (both
random, the calibration written into both images), teg_dyn plus the
hysteresis around 7FF0h and past FFFFh; iga_dif_min and its base equal or
one apart, iga_ref_cor below and above their minimum. The curves are the
firmware's own.
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

LV_AST, LV_CDN, LV_PL = 0xFD2A, 0xFD50, 0xFD52
IGA_REF_COR, IGA_DIF_MIN, IGA_MIN_TEG, IGA_DIF_MIN_TEG, IGA_DIF_MIN_TEG_BAS = (
    0xC205, 0xC2DC, 0xC2E1, 0xC2E2, 0xC2E3)
EFF_IGA_MIN_TEG, TEG_DYN_HYS, TEG_DYN = 0xCAAC, 0xCAAE, 0xCD00
C_TEG_MAX_IGA, C_TEG_MAX_IGA_HYS = 0x90764, 0x90766


def flag(rng, w, bit, p_set):
    w &= ~(1 << bit)
    return w | (1 << bit) if rng.random() < p_set else w


def word(v):
    return (v & 0xFFFF).to_bytes(2, "little")


def hys(rng):
    lim = rng.getrandbits(16) if rng.random() < 0.3 else rng.randint(0, 0x7FF0)
    h = (lim + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.6 else rng.getrandbits(16)
    add = rng.getrandbits(16) if rng.random() < 0.3 else rng.randint(0, 0x200)
    dyn = (0x7FF0 - add + rng.randint(-3, 3)) & 0xFFFF if rng.random() < 0.5 else rng.getrandbits(16)
    return {
        LV_PL: flag(rng, rng.getrandbits(16), 4, 0.15),
        LV_CDN: flag(rng, rng.getrandbits(16), 11, 0.15),
        TEG_DYN_HYS: h, TEG_DYN: dyn,
        "cal": {C_TEG_MAX_IGA: word(lim), C_TEG_MAX_IGA_HYS: word(add)},
    }


def iga(rng):
    d = rng.getrandbits(8)
    bas = (d + rng.randint(-1, 1)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)
    ref = (min(d, bas) + rng.randint(-2, 2)) & 0xFF if rng.random() < 0.5 else rng.getrandbits(8)
    return {
        LV_AST: flag(rng, rng.getrandbits(16), 6, 0.85),
        LV_PL: flag(rng, rng.getrandbits(16), 4, 0.15),
        LV_CDN: flag(rng, rng.getrandbits(16), 11, 0.15),
        IGA_DIF_MIN: bytes([d]), IGA_DIF_MIN_TEG_BAS: bytes([bas]), IGA_REF_COR: bytes([ref]),
    }


TESTS = [
    Case("Calc_TEG_Dyn_Hys", hys, returns=(), runs=3000),
    Case("Calc_IGA_Min_TEG", iga, returns=(), runs=3000),
    Case("Reset_iga_min_teg_6dc", returns=(), runs=300),
]
