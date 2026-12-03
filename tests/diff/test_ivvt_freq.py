"""asw/ivvt/ivvt_freq.c against the assembly it replaced (ivvt_freq.a66).

The cam structures the intake's (0CADAH, 0CBCAH) in most runs, else
structures in RAM (0CF00H, 0CEA0H); the argument's pointers (at 0CE00H)
at random bytes (0CE40H..), the hold table's pointer (master +0C0H) at
random words (0CE80H) with ip_idx 0-7. The hold PWM's frequency random,
below 5, around 16Eh, dividing the clock exactly or equal to the last
one, its flags random. The tables are the calibration's. The write to
PW3 (an SFR) isn't compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "9bae507"     # last commit with the assembly version

ARG, BYTES, HOLDT = 0xCE00, 0xCE40, 0xCE80


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def inputs(rng):
    m = 0xCADA if rng.random() < 0.8 else 0xCF00
    s = 0xCBCA if rng.random() < 0.8 else 0xCEA0
    frq = rng.choice((rng.getrandbits(16), rng.randint(0, 6), 0x16D, 0x16E, 0x16F, rng.randint(5, 0x16D),
                      500, 1000, 2000, 200, 250, 300))
    v = {ram("p_ivvt_cam_m"): w(m), ram("p_ivvt_cam_s"): w(s), "R12": ARG,
         ARG: b"".join(w(BYTES + 2 * i) for i in range(5)), BYTES: rnd(rng, 10), HOLDT: rnd(rng, 16),
         m + 0xB4: w(rng.getrandbits(16)), m + 0xC0: w(HOLDT), m + 0xD4: rnd(rng, 4),
         m + 0xEA: b(rng.choice((0, 0, rng.getrandbits(8)))), m + 0xEC: w(rng.getrandbits(16)),
         s + 4: b(rng.getrandbits(8)), s + 0x12: rnd(rng, 2),
         ram("ip_idx"): b(rng.randint(0, 7)), ram("vb"): b(rng.getrandbits(8)),
         ram("tmag_ivvt"): b(rng.getrandbits(8)),
         ram("state_ivvt"): w(rng.choice((2, 2, rng.getrandbits(16)))),
         ram("lv_ct"): w(rng.getrandbits(16)), ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)),
         ram("state_out_req"): w(rng.getrandbits(16) & ~(0x800 if rng.random() < 0.7 else 0)),
         ram("lv_act_cle_slv_ivvt"): w(rng.getrandbits(16)), ram("ivvtpwm_cle_slv"): b(rng.getrandbits(8)),
         ram("ivvthpwm_frq"): w(frq),
         ram("ivvt_hpwm_frq_z"): w(rng.choice((frq, frq, rng.getrandbits(16)))),
         ram("ivvt_hpwm_rdy"): b(rng.choice((0, 1))), ram("hld_adj_ivvt_in_1"): b(rng.choice((0, 1))),
         ram("ivvt_hpwm_div"): w(rng.getrandbits(16)),
         ram("ivvt_in_1_struct_hpwm_ivvt_ivvtpwm"): w(rng.getrandbits(16))}
    return v


TESTS = [Case("Calc_IVVT_PWM_Freq", inputs, returns=(), runs=2000),
         Case("Calc_IVVT_PWM_Freq_2", inputs, returns=(), runs=2000),
         Case("IVVT_OCV_Meas_2", inputs, returns=(), runs=6000),
         Case("Calc_IVVT_HPWM_Freq", inputs, returns=(), runs=4000)]
