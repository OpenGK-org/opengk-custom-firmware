"""Part of asw/imob/imob_fail.c against imob_fail.a66, which it came from.

The RAM state 1, 2, 4 or random, the counters 0, 1, FEh, FFh or random,
the timers 0, 1 or random, the security delay on its limit, the status
words random; the event ring's indexes 0-31, equal or one apart.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with these in imob_fail.a66


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pick(rng, *xs, bits=8):
    return rng.choice(xs + (rng.getrandbits(bits),))


def inputs(rng):
    wr = rng.getrandbits(5)
    d = rng.getrandbits(8)
    v = {ram("imob_data_ram_state_imob"): b(pick(rng, 1, 2, 2, 4, 4)),
         ram("tq_mid_wr"): b(wr), ram("tq_mid_rd"): b(rng.choice(((wr + 1) & 31, (wr + 2) & 31, wr))),
         ram("n_32"): b(pick(rng, 0, 0)),
         ram("ctr_dly_secu_2_imob"): b(rng.choice((d, d - 1, d + 1, rng.getrandbits(8)))),
         "cal": {cal("c_dly_secu_2_imob"): b(d), cal("c_max_dly_act_imob"): b(rng.getrandbits(8))}}
    for n in ("ctr_key_fast_imob", "imob_resp_ready", "ctr_t_lih_imob", "ctr_dly_secu_a_imob"):
        v[ram(n)] = b(pick(rng, 0, 1, 0xFE, 0xFF))
    for n in ("ctr_dly_lock_imob", "ctr_dly_lih_imob"):
        v[ram(n)] = w(pick(rng, 0, 1, bits=16))
    for n in ("lv_cam_err", "imob_bw", "lv_fmy_imob", "lv_er_carb_b4", "lv_cdn_diag_maf_dif_ch_int", "lv_ecu_stat"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Imob_Ctl_Data", inputs, returns=(), runs=3000),
         Case("Imob_State_Tick", inputs, returns=(), runs=4000),
         Case("Queue_Imob_Comms_Check", inputs, returns=(), runs=300)]
