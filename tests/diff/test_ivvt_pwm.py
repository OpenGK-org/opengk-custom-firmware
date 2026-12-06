"""asw/ivvt/ivvt_pwm.c against ivvt_pwm.a66.

Ctl_IVVT_OCV_PWM with the parameter block its caller passes (4588H, page
28H: the set point and limit bytes at 9012EH/90135H, the tables as
calibrated), Set_IVVT_PWM_State. The master structure the intake's
(0CADAH) or one at 0E200H, the slave the intake's 0CBCAH or one at
0E100H; their bytes random but: the active flag (+0A0H), the state
words +34H/+36H and the flags +64H-+66H, +0A1H-+0A3H, +0EEH 0, 1, 2 or
random; the history index +69H 0-31H; the T1 times (+4, +24H, +28H,
+2CH) within 4-5000 of each other (the period's division by their
difference needs a divisor), the model words +5EH/+60H around the set
point, +54H not 0. state_ivvt 0, 2, 3 or random, state_ivvt_tran 5, 8
or random, n_32 around the end position's speed; the hold flags. T1 is
stopped (T01CON 0). CC16IC
and CCM4 random (interrupts are off) and compared after the call. The
measurement's delay (+58H against t_dly_mes_ivvt) around its threshold
in some runs, and the PWM frequency 97 or 1933 (the divisors where
2DC6CH and 2DC6DH divide differently) in some.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b93b158"

BLK = 0x4588


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def l(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def flag(rng):
    return b(rng.choice((0, 0, 1, 1, 2, rng.getrandbits(8))))


def small(rng):
    return w(rng.choice((0, 0, rng.randint(-20, 20), rng.randint(-300, 300), rng.getrandbits(16))))


def inputs(rng):
    M = rng.choice((0xCADA, 0xCADA, 0xCADA, 0xE200))
    S = rng.choice((0xCBCA, 0xCBCA, 0xE100))
    sp = rng.getrandbits(8)
    m = bytearray(rng.getrandbits(8) for _ in range(0xF0))
    s = bytearray(rng.getrandbits(8) for _ in range(0x20))
    icm, t1 = rng.getrandbits(16), rng.getrandbits(15)
    now = (icm << 16) | t1                                      # what Read_T1_Extended reads
    t = now - rng.choice((0, rng.randint(0, 0x100), rng.randint(0, 4000)))

    def put(o, v):
        m[o:o + len(v)] = v

    put(0x04, l(t))
    for o in (0x24, 0x28, 0x2C):
        r = rng.random()
        put(o, l(t - rng.randint(4, 5000) if r < 0.6 else now - rng.randint(0, 0x100) if r < 0.85
                 else t + rng.randint(4, 5000)))
    put(0x34, w(rng.choice((0, 1, 2, 3, rng.getrandbits(16)))))
    put(0x36, w(rng.choice((0, 0, 1, 2, rng.getrandbits(16)))))
    for o in (0x38, 0x3A, 0x3C, 0x3E, 0x40, 0x44, 0x46, 0x48, 0x4A, 0x4C, 0x56):
        put(o, small(rng))
    put(0x54, w(rng.choice((0x100, 0x1000, rng.randint(1, 0xFFFF)))))
    put(0x5E, w((sp << 8) + rng.randint(-0x600, 0x600)))
    put(0x60, w((sp << 8) + rng.randint(-0x600, 0x600)))
    put(0x62, w(rng.getrandbits(rng.choice((4, 9, 16)))))
    for o in (0x64, 0x65, 0x66, 0x67, 0x6A, 0xA0, 0xA0, 0xA1, 0xA2, 0xA3, 0xEE):
        m[o] = flag(rng)[0]
    m[0x69] = rng.choice((0, 0x30, 0x31, rng.randrange(0x32)))
    m[0x6D] = rng.choice((sp, sp + 1, rng.getrandbits(8))) & 0xFF
    m[0x14] = rng.choice((sp, sp - 5, rng.getrandbits(8))) & 0xFF
    for i in range(0x32):
        m[0x6E + i] = (sp + rng.randint(-8, 8)) & 0xFF
    s[4] = rng.choice((sp, sp + 3, rng.getrandbits(8))) & 0xFF
    for o in (0x0E, 0x10, 0x11, 0x12, 0x13):
        s[o] = rng.choice((0, 0x31, 0x32, 0x33, rng.getrandbits(8)))
    tdly = rng.getrandbits(16)
    if rng.random() < 0.3:
        s[0x11] = s[0x10]
        b6b = min(s[0x10], 0x32)
        put(0x58, w(tdly - ((3 * b6b << 6) >> 7) + rng.choice((-1, 0, 1))))
    c_di = rng.getrandbits(8)
    n32 = rng.choice((c_di, c_di + 1, c_di - 1, c_di + 5, rng.getrandbits(8))) & 0xFF
    hld = rng.choice((0, 1, rng.getrandbits(8)))
    v = {M: bytes(m), S: bytes(s), ram("p_ivvt_cam_m"): w(M), ram("p_ivvt_cam_s"): w(S), "R12": BLK,
         ram("state_ivvt"): w(rng.choice((0, 2, 2, 2, 3, rng.getrandbits(16)))),
         ram("state_ivvt_tran"): w(rng.choice((5, 8, rng.getrandbits(16)))),
         ram("n_32"): b(n32), ram("toil"): b(rng.getrandbits(8)), ram("vb"): b(rng.getrandbits(8)),
         ram("tmag_ivvt"): b(rng.getrandbits(8)), ram("t_dly_mes_ivvt"): w(tdly),
         ram("ivvt_hld_edge"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))), ram("hld_adj_ivvt_in_1"): b(hld),
         ram("ivvtepwm_frq"): w(rng.choice((0, 1, 2, 97, 1933, rng.randint(2, 2000), rng.getrandbits(16)))),
         ram("ivvt_in_struct_ctl_cam_ivvt_ivvtepwm"): b(rng.choice((0xFF, 0, rng.getrandbits(8)))),
         ram("ign_cc_mode"): w(icm), 0xFF50: w(0), "T1": t1, "XP3IC": 0,
         ram("ivvt_epwm_frq"): w(rng.getrandbits(16)), ram("t_stop_adj_ivvt_in_1"): w(rng.getrandbits(16)),
         "CC16IC": rng.getrandbits(16), "CCM4": rng.getrandbits(16),
         "cal": {0x9012E: b(sp), 0x90135: b(rng.getrandbits(8)),
                 cal("c_n_di_cam_ctl_end_psn_ivvt"): b(c_di),
                 cal("c_n_hys_cam_ctl_end_psn_ivvt"): b(rng.choice((0, 3, rng.getrandbits(8)))),
                 cal("c_t_sum_if_min_ivvt"): w(rng.getrandbits(rng.choice((8, 12, 16))))}}
    return v


TESTS = [Case("Ctl_IVVT_OCV_PWM", inputs, returns=("CC16IC", "CCM4"), runs=4000),
         Case("Set_IVVT_PWM_State", inputs, returns=("CC16IC", "CCM4"), runs=500)]
