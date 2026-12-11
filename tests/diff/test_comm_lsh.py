"""asw/comm/comm_lsh.c against the assembly it replaced (comm_lsh.a66).

Each function. Calc_LSH_Down_OBD2_Temp (far): p_lam_bank1 at a record
at 0E200H; the state 0-7 or random; the enabling flags clear in most
runs; the heater's state 4 and its duty and the battery around their
windows; the delay, the energy, the samples and the catalyst temperature
around their limits; the resistance sample new or not.
Calc_RBM_LSH_Down_OBD2 (far): the counters random or 0, the state bits.
Diag_Cat_Eff_Ena (near): the coolant, speed and catalyst condition
around their limits, the heater ready in most runs; the result in RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4864d39"     # last commit with the assembly version

REC = 0xE200


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def temp(rng):
    c = {}
    r = bytearray(rng.getrandbits(8) for _ in range(0x1C0))
    r[0x1B6:0x1B8] = w(rng.choice((0, 1, 2, 3, 4, 5, 6, 7, rng.getrandbits(16))))
    dly = rng.getrandbits(8)
    r[0x1B8] = dly
    c[cal("c_t_dly_lsh_down_obd2")] = b(rng.choice((dly, dly + 1, 0)))
    egy = rng.getrandbits(16)
    r[0x1AE:0x1B0] = w(egy)
    c[cal("c_egy_min_lsh_down_obd2")] = w(near(rng, egy, 16))
    if rng.random() < 0.4:
        r[0x1AC:0x1AE] = r[0xE6:0xE8]
    n0, n2 = rng.choice((0x3FF, 0x3FE, rng.getrandbits(10))), rng.choice((0x3FF, 0x3FE, rng.getrandbits(10)))
    r[0x1B0:0x1B2] = w(n0)
    r[0x1B2:0x1B4] = w(n2)
    c[cal("c_tcc_stc_lsh_down_obd2")] = w(near(rng, n0 + 1, 10))
    c[cal("c_frc_stc_lsh_down_obd2")] = w(near(rng, n2, 10))
    rs = rng.getrandbits(16)
    r[0xE8:0xEA] = w(rs)
    c[cal("c_r_thd_lsh_down_obd2")] = w(near(rng, rs, 16))
    vb, pwm, tc = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(16)
    r[0x106:0x108] = w(rng.choice((4, 4, 4, 3, rng.getrandbits(16))))
    r[0x108] = pwm
    c[cal("c_vb_min_lsh_down_obd2")] = b(near(rng, vb - 1))
    c[cal("c_vb_max_lsh_down_obd2")] = b(near(rng, vb + 1))
    c[cal("c_pwm_min_lsh_down_obd2")] = b(near(rng, pwm - 1))
    c[cal("c_pwm_max_lsh_down_obd2")] = b(near(rng, pwm + 1))
    c[cal("c_temp_min_lsh_down_obd2")] = w(near(rng, tc, 16))
    c[cal("c_temp_set_lsh_down_obd2")] = w(rng.getrandbits(16))
    ok = rng.random() < 0.8
    return {REC: bytes(r), ram("p_lam_bank1"): w(REC),
            ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)), ram("vb"): b(vb), ram("temp_cat_word"): w(tc),
            ram("maf_kgh"): w(rng.getrandbits(16)),
            ram("lv_ecu_stat"): w((rng.getrandbits(16) | (0x200 if ok else 0)) & ~0x4000),
            ram("lv_pl"): w(rng.getrandbits(16) & (~0x10 if ok else 0xFFFF)),
            ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & (~0x800 if ok else 0xFFFF)),
            ram("lv_cat_diag_inh_1"): w(rng.getrandbits(16) & (~0x800 if ok else 0xFFFF)),
            ram("ls_down_cur_carrier"): w(rng.getrandbits(16) | (1 if ok else 0)),
            ram("lv_err_pres_mwss"): w(rng.getrandbits(16)), "cal": c}


def rbm(rng):
    return {ram("p_lam_bank1"): w(REC), REC + 0x1B6: w(rng.choice((7, 7, rng.getrandbits(16)))),
            ram("obd_sf"): w(rng.getrandbits(16) | (0x2000 if rng.random() < 0.8 else 0)),
            ram("state_rbm_lsh_down_obd2"): b(rng.getrandbits(8)),
            ram("lv_lam_lim_1_err"): w(rng.getrandbits(16)),
            ram("ctr_comp_rbm_lsh_down_obd2"): w(rng.choice((0, 1, rng.getrandbits(8), rng.getrandbits(16)))),
            ram("ctr_cdn_rbm_lsh_down_obd2"): w(rng.choice((0, 1, 8, rng.getrandbits(16))))}


def ena(rng):
    c = {}
    t, v, k = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_tco_min_cat")] = b(near(rng, t))
    c[cal("c_vs_min_cat")] = b(near(rng, v))
    c[cal("c_vs_max_cat")] = b(near(rng, v))
    c[cal("c_temp_cat_min_ls_down_diag")] = b(near(rng, k))
    return {ram("p_lam_bank1"): w(REC), REC + 0x106: w(rng.choice((4, 4, 4, rng.getrandbits(16)))),
            ram("ls_down_cur_carrier"): w(rng.getrandbits(16) | (1 if rng.random() < 0.8 else 0)),
            ram("tco"): b(t), ram("vs"): b(v), ram("lv_cat_diag_cond"): b(k),
            ram("lv_cat_diag_inh_1"): w(rng.getrandbits(16)),
            ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000),
            ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)), "cal": c}


def flags(rng):
    return {ram("state_rbm_lsh_down_obd2"): b(rng.getrandbits(8))}


TESTS = [Case("Calc_LSH_Down_OBD2_Temp", temp, returns=(), runs=6000),
         Case("Calc_RBM_LSH_Down_OBD2", rbm, returns=(), runs=2000),
         Case("Diag_Cat_Eff_Ena", ena, returns=("RL4",), near=True, runs=3000),
         Case("Reset_temp_dif_lsh_down_obd2_08e", returns=(), runs=50),
         Case("Reset_state_rbm_lsh_down_obd2_0ac", returns=(), runs=50),
         Case("ClrBits_state_rbm_lsh_down_obd2_0b6", flags, returns=(), runs=100)]
