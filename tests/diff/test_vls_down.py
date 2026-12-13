"""asw/vls/vls_down.c against the assembly it replaced (vls_down.a66).

p_lam_bank1 points to a structure in RAM (0CE00H; 0D800H and up is flash).
The signal (adc_vls_down, or kept when lv_err_com_resp_imob bit 6 holds), the
ring index (0..7: the wrap at 6), the ring, its sum (any, so the signed
division by 6 meets negatives and both ends) and the delay (mostly 0, so
the envelopes run); the envelopes and their midpoints drawn near the
signal, the hysteresis limits in calibration from 0 up. The readiness
check's thresholds around the drawn signal.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7781805"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def word(rng):
    return rng.choice((0, 1, 0xFFFF, 0x8000, 0x7FFF)) if rng.random() < 0.15 else \
        rng.getrandbits(rng.choice((6, 10, 13, 16)))


def flags(rng, bits, p=0.5):
    x = rng.getrandbits(16)
    for b in bits:
        x = x | 1 << b if rng.random() < p else x & ~(1 << b)
    return w(x)


def inputs(rng):
    vls = rng.getrandbits(10)
    near = lambda x: x + rng.randint(-40, 40) if rng.random() < 0.7 else word(rng)  # noqa: E731
    v = {ram("p_lam_bank1"): w(BANK), ram("adc_vls_down"): w(rng.choice((vls, rng.getrandbits(16)))),
         BANK + 0x96: w(near(vls)), BANK + 0x9A: w(near(vls)), BANK + 0x9C: w(near(vls)),
         BANK + 0x9E: w(near(vls) << 6), BANK + 0xA0: w(near(vls) << 6),
         BANK + 0xA2: w(word(rng)), BANK + 0xA4: w(word(rng)), BANK + 0xA6: w(word(rng)),
         BANK + 0xAA: w(rng.choice((0, 0, 1, 2, word(rng)))), BANK + 0xAC: w(near(vls)),
         BANK + 0xAE: b"".join(w(word(rng)) for _ in range(6)), BANK + 0xBA: w(word(rng)),
         BANK + 0xBC: bytes([rng.choice((0, 1, 4, 5, 6, 7, rng.getrandbits(8)))])}
    for n, bits, p in (("lv_err_com_resp_imob", (6,), 0.3), ("lv_cdn_diag_maf_dif_ch_int", (11,), 0.2),
                       ("lv_pl", (2, 9), 0.6), ("ls_down_cur_carrier", (0, 1, 2, 3), 0.5),
                       ("lv_cam_ad_di_ivvt", (10,), 0.6)):
        v[ram(n)] = flags(rng, bits, p)
    if rng.random() < 0.5:     # lv_pl bit 2 (after start) mostly clear here
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~4)
    v[ram("ctr_ls_down_ready")] = bytes([rng.choice((9, 10, 11, rng.getrandbits(8)))])
    v[ram("lam_bank_1_ls_down_struct_ls_down_carrier")] = w(word(rng))
    v[ram("lam_bank_1_ls_down_struct_vls_down")] = w(near(vls))
    v[ram("temp_cat_word")] = w(word(rng))
    v["cal"] = {cal("c_vls_down_mmv_hys_min"): w(rng.choice((0, 1, 100, rng.getrandbits(14)))),
                cal("c_fac_vls_down_mmv_hys"): bytes([rng.getrandbits(8)]),
                cal("c_vls_afr_ready"): w(near(vls)), cal("c_vls_afl_ready"): w(near(vls)),
                cal("c_temp_cat_down_ls_ready"): w(word(rng))}
    return v


TESTS = [Case("Reset_VLS_Down", inputs, returns=(), runs=200),
         Case("Init_LS_Down", inputs, returns=(), runs=300),
         Case("Nop_b60cc", inputs, returns=(), runs=20),
         Case("Calc_LS_Down_Sig", inputs, returns=(), runs=8000),
         Case("LS_Down_ReadyCheck", inputs, returns=(), runs=3000)]
