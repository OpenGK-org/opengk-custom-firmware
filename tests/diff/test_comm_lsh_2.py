"""asw/comm/comm_lsh_2.c against the assembly it replaced (comm_lsh_2.a66).

Each function (far). Calc_LSH_Up_OBD2_Temp: p_lam_bank1 at a record at
0E200H, R9 (the caller's heater record, with lv_cam_ad_di_ivvt bit 9) at
0E400H or bank 1's at 0C916H; the state 0-7 or random; the enabling
flags clear in most runs; the heater's state 4 and its PWM and the
battery around their windows; the delay, the energy, the samples and
the exhaust temperature around their limits; the resistance sample new
or not. Calc_RBM_LSH_Up_OBD2: the counters random or 0, the state bits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "58330fe"     # last commit with the assembly version

REC, HTR = 0xE200, 0xE400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def temp(rng):
    c = {}
    r = bytearray(rng.getrandbits(8) for _ in range(0x1B0))
    st = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, rng.getrandbits(16)))
    r[0x1A8:0x1AA] = w(st)
    dly = rng.getrandbits(8)
    r[0x1AA] = dly
    c[cal("c_t_dly_lsh_up_obd2")] = b(rng.choice((dly, dly + 1, 0)))
    egy = rng.getrandbits(16)
    r[0x1A0:0x1A2] = w(egy)
    c[cal("c_egy_min_lsh_up_obd2")] = w(near(rng, egy, 16))
    if rng.random() < 0.4:
        r[0x19E:0x1A0] = r[0xC4:0xC6]
    n2, n4 = rng.choice((0x3FF, 0x3FE, rng.getrandbits(10))), rng.choice((0x3FF, 0x3FE, rng.getrandbits(10)))
    r[0x1A2:0x1A4] = w(n2)
    r[0x1A4:0x1A6] = w(n4)
    c[cal("c_tcc_stc_lsh_up_obd2")] = w(near(rng, n2 + 1, 10))
    c[cal("c_frc_stc_lsh_up_obd2")] = w(near(rng, n4, 10))
    rs = rng.getrandbits(16)
    r[0xC6:0xC8] = w(rs)
    c[cal("c_r_thd_lsh_up_obd2")] = w(near(rng, rs, 16))
    vb, pwm, teg = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(16)
    c[cal("c_vb_min_lsh_up_obd2")] = b(near(rng, vb - 1))
    c[cal("c_vb_max_lsh_up_obd2")] = b(near(rng, vb + 1))
    c[cal("c_pwm_min_lsh_up_obd2")] = b(near(rng, pwm - 1))
    c[cal("c_pwm_max_lsh_up_obd2")] = b(near(rng, pwm + 1))
    c[cal("c_temp_min_lsh_up_obd2")] = w(near(rng, teg, 16))
    c[cal("c_temp_set_lsh_up_obd2")] = w(rng.getrandbits(16))
    h = HTR if rng.random() < 0.5 else 0xC916
    di = rng.getrandbits(16)
    di = di | 0x200 if h == HTR else di & ~0x200
    ok = rng.random() < 0.8
    v = {REC: bytes(r), ram("p_lam_bank1"): w(REC), "R9": h,
         h: w(rng.choice((4, 4, 4, 3, rng.getrandbits(16)))) + b(pwm),
         ram("lv_cam_ad_di_ivvt"): w(di), ram("vb"): b(vb), ram("teg_dyn"): w(teg),
         ram("maf_kgh"): w(rng.getrandbits(16)),
         ram("lv_ecu_stat"): w((rng.getrandbits(16) | (0x200 if ok else 0)) & ~0x4000),
         ram("lv_pl"): w(rng.getrandbits(16) & (~0x10 if ok else 0xFFFF)),
         ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & (~0x800 if ok else 0xFFFF)),
         ram("lv_cat_diag_inh_1"): w(rng.getrandbits(16) & (~0x200 if ok else 0xFFFF)),
         ram("state_lam_ctl2"): w(rng.getrandbits(16) | (0x100 if ok else 0)),
         ram("lv_act_diagcps"): w(rng.getrandbits(16)), "cal": c}
    return v


def rbm(rng):
    return {ram("p_lam_bank1"): w(REC), REC + 0x1A8: w(rng.choice((7, 7, rng.getrandbits(16)))),
            ram("obd_sf"): w(rng.getrandbits(16) | (0x2000 if rng.random() < 0.8 else 0)),
            ram("state_rbm_lsh_up_obd2"): b(rng.getrandbits(8)),
            ram("lv_lam_lim_1_err"): w(rng.getrandbits(16)),
            ram("ctr_comp_rbm_lsh_up_obd2"): w(rng.choice((0, 1, rng.getrandbits(8), rng.getrandbits(16)))),
            ram("ctr_cdn_rbm_lsh_up_obd2"): w(rng.choice((0, 1, 8, rng.getrandbits(16))))}


def flags(rng):
    return {ram("state_rbm_lsh_up_obd2"): b(rng.getrandbits(8))}


TESTS = [Case("Calc_LSH_Up_OBD2_Temp", temp, returns=(), runs=6000),
         Case("Calc_RBM_LSH_Up_OBD2", rbm, returns=(), runs=2000),
         Case("Reset_temp_dif_lsh_up_obd2_66c", returns=(), runs=50),
         Case("Reset_state_rbm_lsh_up_obd2_864", returns=(), runs=50),
         Case("ClrBits_state_rbm_lsh_up_obd2_86e", flags, returns=(), runs=100)]
