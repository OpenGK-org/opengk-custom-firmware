"""asw/ivvt/ivvt_cam_2.c against the assembly it replaced (ivvt_cam_2.a66).

IVVT inhibited or not; the state word 2, 4 or other, lv_dc_rbm bit 15; the
full-load, warm-up and diagnosis flags each set or clear; the time after
start around c_t_ast_ivvt (written into both images); pv_av and the speed
random (the firmware's own curves and map).
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

INH, LV_CAM_SP_ADD, SP_ADD, SP_VALUE = 0xCADA, 0xCBE9, 0xCBE2, 0xCBE8
TCO_ST, ADD_IS, ADD_PL, STATE, T_AST, MAF_IVVT, N_C93C, PV_AV = (
    0xF4A8, 0xCBE4, 0xCBE6, 0xC578, 0xF848, 0xF710, 0xC93C, 0xC219)
LV_DC_RBM, LV_PL, LV_CH, LV_CDN = 0xFD12, 0xFD52, 0xFD20, 0xFD50
C_T_AST = 0x906CA


def flags(rng, bits, p=0.3):
    w = rng.getrandbits(16)
    for b in bits:
        w &= ~(1 << b)
        if rng.random() < p:
            w |= 1 << b
    return w


def inputs(rng):
    lim = rng.getrandbits(16)
    return {
        INH: bytes([0 if rng.random() < 0.8 else rng.getrandbits(8)]),
        TCO_ST: bytes([rng.getrandbits(8)]), ADD_IS: rng.getrandbits(16), ADD_PL: rng.getrandbits(16),
        STATE: rng.choice((2, 4, 4, 0, 3, rng.getrandbits(16))),
        LV_DC_RBM: flags(rng, (15,), 0.6), LV_PL: flags(rng, (1, 2), 0.15), LV_CH: flags(rng, (4,), 0.8),
        LV_CDN: flags(rng, (14,), 0.3),
        T_AST: (lim + rng.randint(-1, 1)) & 0xFFFF if rng.random() < 0.3 else rng.getrandbits(16),
        MAF_IVVT: rng.getrandbits(16), N_C93C: rng.getrandbits(16), PV_AV: bytes([rng.getrandbits(8)]),
        "cal": {C_T_AST: lim.to_bytes(2, "little")},
    }


TESTS = [
    Case("Calc_Cam_Sp_Add_2", inputs, returns=(), runs=3000),
    Case("Calc_IVVT_CamSp_Add", inputs, returns=(), runs=2000),
    Case("Calc_Cam_Sp_Add", inputs, returns=(), runs=300),
]
