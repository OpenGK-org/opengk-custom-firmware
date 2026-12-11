"""asw/imob/imob_fail.c against the assembly it replaced (imob_fail.a66 and
imob_smartra.a66).

Imob_CmdFail_WarnLamp (far, from the task table). The RAM state 0-5 or
random; in state 1 an error bit set and limp-home off in most runs, the
code entry's step 0-6 or random, its timers (t_off_lih_imob, t_on_lih_imob) around
the calibrated windows, the press and digit counters (ctr_turn_lih_imob 0-10,
ctr_digit_lih_imob 0-4), the code equal to the stored one or not, the wrong-code
counter 0-3 or 0FFh; the flag words random; the limp-home timer 0 or not;
the security wait's inputs either way, the speed and engine speed around
their limits; the command 0-8 or random, the retry counter 0-2, the send
state 1 or not; the lamp's longest request 0 in half the runs (so the
lamp's time is kept).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "59aa18c"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(8))) & 0xFF


def inputs(rng):
    c, v = {}, {}
    st = rng.choice((0, 1, 1, 1, 1, 2, 3, 4, 5, rng.getrandbits(8)))
    v[ram("imob_data_ram_state_imob")] = b(st)
    fmy = rng.getrandbits(16)
    if rng.random() < 0.7:
        fmy &= ~2                               # limp-home not active
    v[ram("lv_fmy_imob")] = w(fmy)
    v[ram("lv_ecu_err")] = w(rng.getrandbits(16) | (0x8000 if rng.random() < 0.7 else 0))
    v[ram("imob_bw")] = w(rng.getrandbits(16))
    v[ram("lv_er_carb_b4")] = w(rng.getrandbits(16))
    v[ram("state_lih_imob")] = b(rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(8))))
    v[ram("lv_ecu_stat")] = w(rng.getrandbits(16) & ~0x4000)
    v[ram("imob_sdr_ctr")] = b(rng.choice((1, 1, 4, rng.getrandbits(8))))
    t96, t97 = rng.getrandbits(8), rng.getrandbits(8)
    v[ram("t_off_lih_imob")] = b(t96)
    v[ram("t_on_lih_imob")] = b(t97)
    for k in ("c_dly_lih_min_1_imob", "c_dly_lih_min_3_imob", "c_dly_lih_max_3_imob"):
        c[cal(k)] = b(near(rng, t97))
    for k in ("c_dly_lih_min_2_imob", "c_dly_lih_max_2_imob", "c_dly_lih_min_4_imob", "c_dly_lih_max_4_imob"):
        c[cal(k)] = b(near(rng, t96))
    for k in ("c_dly_lih_5_imob", "c_dly_lih_imob", "c_dly_lock_imob", "c_dly_secu_a_imob",
              "c_max_dly_act_imob"):
        c[cal(k)] = b(rng.getrandbits(8))
    v[ram("ctr_turn_lih_imob")] = b(rng.choice((0, 1, 8, 9, 10, rng.getrandbits(8))))
    v[ram("ctr_digit_lih_imob")] = b(rng.choice((0, 2, 3, 4, rng.getrandbits(8))))
    code = rng.getrandbits(16)
    v[ram("pin_lih_imob")] = w(code)
    v[ram("imob_sdr_b5")] = w(rng.choice((code, code, code ^ 1, rng.getrandbits(16))))
    v[ram("ctr_imob_nvm_2")] = b(rng.choice((0, 1, 2, 3, 0xFF, 0xFE, rng.getrandbits(8))))
    v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(rng.getrandbits(16))
    v[ram("ctr_dly_lih_imob")] = w(rng.choice((0, 0, rng.getrandbits(16))))
    v[ram("n_32")] = b(rng.choice((0, rng.getrandbits(8))))
    v[ram("imob_e7c6")] = b(rng.choice((0, 0, rng.getrandbits(8))))
    vs, n = rng.getrandbits(8), rng.getrandbits(8)
    v[ram("imob_data_ctl_vs_imob")] = b(vs)
    v[ram("imob_data_ctl_n_32_imob")] = b(n)
    c[cal("c_vs_secu_b_imob")] = b(near(rng, vs))
    c[cal("c_n_secu_b_imob")] = b(near(rng, n))
    v[ram("smartra_cmd")] = b(rng.choice((0, 0, 1, 2, 3, 4, 5, 6, 7, 8, rng.getrandbits(8))))
    v[ram("smartra_send_state")] = b(rng.choice((1, 1, 2, rng.getrandbits(8))))
    v[ram("ctr_ack_imob")] = b(rng.choice((0, 1, 2, rng.getrandbits(8))))
    v[ram("smartra_comms_status")] = w(rng.getrandbits(16))
    v[ram("lv_err_com_resp_imob")] = w(rng.getrandbits(16))
    v[ram("state_out_req")] = w(rng.getrandbits(16))
    v[ram("imob_lamp_code")] = w(rng.choice((0, rng.getrandbits(16))))     # the lamp's longest request
    v["cal"] = c
    return v


TESTS = [Case("Imob_CmdFail_WarnLamp", inputs, returns=(), runs=8000)]
