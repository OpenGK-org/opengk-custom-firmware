"""asw/imob/imob_warn.c against the assembly it replaced (imob_warn.a66).

The immobiliser flag words random with the gates (lv_conf_mis bit 8,
imob_bw bit 8, lv_ecu_stat bit 9, ...) mostly open; the states and counters
drawn at and around their tested values (ctr_lamp_imob 0/1/2, the lamp delay
0/1, the ignition delay 0/1, the fast-key byte around its window, the
lamp counter at 0 and FFh). Imob_Update_WarnLamp's code in R12: 0, small,
around lv_lam_ca46, or random. The DTC record runs as it is on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "274d9be"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, on=(), p=0.7):
    x = rng.getrandbits(16)
    for n in on:
        x = x | 1 << n if rng.random() < p else x & ~(1 << n)
    return w(x)


def inputs(rng):
    lo, hi = rng.getrandbits(8), rng.getrandbits(8)
    ca46 = rng.choice((0, 1, 5, rng.getrandbits(16)))
    v = {ram("lv_conf_mis"): flags(rng, (2, 8), 0.7),
         ram("imob_bw"): flags(rng, (8,), 0.6),
         ram("lv_fmy_imob"): w(rng.getrandbits(16)),
         ram("lv_ecu_stat"): flags(rng, (9,), 0.8),
         ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11,), 0.8),
         ram("state_out_req"): flags(rng, (10,), 0.3),
         ram("imob_sdr_ctr"): b(rng.choice((1, 1, 0, rng.getrandbits(8)))),
         ram("ctr_lamp_imob"): w(rng.choice((0, 1, 2, 3, rng.getrandbits(16)))),
         ram("imob_data_ram_state_imob"): b(rng.choice((1, 2, 3, rng.getrandbits(8)))),
         ram("ctr_key_fast_imob"): b(rng.choice((0, lo, lo + 1, hi, hi - 1, rng.getrandbits(8)))),
         ram("imob_learn_act"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("ans_err_com_imob"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("key_state_imob"): b(rng.choice((2, 2, rng.getrandbits(8)))),
         ram("smartra_cmd"): b(rng.choice((0, 0, rng.getrandbits(8)))),
         ram("lv_lam_ca46"): w(ca46),
         ram("pwl_dly_ctr"): b(rng.choice((0, 1, 0xFF, rng.getrandbits(8)))),
         ram("t_ign_dly_imob"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         "R12": rng.choice((0, 0, 1, 7, ca46, ca46 + 1, rng.getrandbits(16))) & 0xFFFF,
         "cal": {cal("c_key_fast_min2_imob"): b(lo), cal("c_key_fast_max2_imob"): b(hi),
                 cal("c_key_fast_max1_imob"): b(rng.choice((lo, hi, rng.getrandbits(8))))}}
    for n in ("lv_ecu_err", "lv_im_acin", "lv_er_carb_b4", "lv_carb_err"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Imob_DTC_update_comms", inputs, returns=(), runs=1000),
         Case("SMARTRA_auth_begin", inputs, returns=(), runs=4000),
         Case("SMARTRA_auth_post_update", inputs, returns=(), runs=4000),
         Case("Imob_Update_WarnLamp", inputs, returns=(), runs=2000),
         Case("Imob_WarnLamp_Dly", inputs, returns=(), runs=1000),
         Case("Imob_SetFmy_2", inputs, returns=(), runs=3000),
         Case("Imob_Ign_Delay", inputs, returns=(), runs=2000)]
