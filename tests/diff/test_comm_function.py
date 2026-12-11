"""asw/comm/comm_function.c against the assembly it replaced
(comm_function.a66, imob_comms.a66, imob_sdr.a66, comm_kwp.a66).

KWP_SID31_StartRoutineByLocalId (far): the request at 0E559H, its routine
12H-21H or random, the message length the routine's or random,
bootloader mode bit 4 set in most runs; the immobiliser's state 1-4,
n_32 0 in most, imob_bw bit 10 and kwp_comms_flags bit 11 in all
combinations, the key being learnt 0-4, the SMARTRA write's result 0-5,
the counters at and around their limits, the seed (all of it or but one byte) and
the PIN matching the request in some runs, the warning lamp's delay
(imob_lamp_code) 0 in half, the event queue full or not; the callees as
they are. KWP_App_SubFunction_Dispatcher (far): the local id random,
the sub-function 0-9 or random, the length 3 or not, the handlers as
they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d140d28"

BUF = 0xE559
LENS = {0x12: 2, 0x13: 2, 0x14: 2, 0x15: 2, 0x16: 2, 0x17: 4, 0x18: 4, 0x19: 3, 0x1A: 0x0B,
        0x1B: 3, 0x1C: 3, 0x1D: 3, 0x1E: 3, 0x20: 3, 0x21: 2}


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sid31(rng):
    sid = rng.choice(tuple(LENS) + (0x1F, 0x11, 0x22, rng.getrandbits(8)))
    seed = bytes(rng.getrandbits(8) for _ in range(9))
    data = bytearray(rng.getrandbits(8) for _ in range(12))
    data[0] = rng.choice((1, 1, 2, 0, rng.getrandbits(8)))
    if sid == 0x1A and rng.random() < 0.5:
        data[0:9] = seed
        if rng.random() < 0.3:
            data[rng.randrange(9)] ^= 1 << rng.randrange(8)
    pin = rng.getrandbits(16)
    if sid == 0x18 and rng.random() < 0.5:
        data[0:2] = pin.to_bytes(2, "big")
    wr = rng.getrandbits(5)
    c = {cal("c_ctr_lih_imob"): b(rng.getrandbits(8)), cal("c_dly_lih_imob"): b(rng.getrandbits(8)),
         cal("c_dly_lock_imob"): b(rng.getrandbits(8))}
    lih = rng.getrandbits(8)
    c[cal("c_ctr_lih_imob")] = b(rng.choice((lih, lih + 1, rng.getrandbits(8))))
    return {ram("kwp_req_ptr"): w(BUF), ram("kwp_buf_base"): w(BUF), BUF: bytes([sid]) + bytes(data),
            ram("kwp_msg_len"): w(LENS.get(sid, 2) if rng.random() < 0.8 else rng.choice((2, 3, 4, 0x0B))),
            ram("bl_mode_status_flags"): w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0x10, 0))),
            ram("kwp_comms_flags"): w(rng.getrandbits(16)), ram("imob_bw"): w(rng.getrandbits(16)),
            ram("lv_fmy_imob"): w(rng.getrandbits(16)), ram("lv_carb_err"): w(rng.getrandbits(16)),
            ram("n_32"): b(rng.choice((0, 0, 0, 1))),
            ram("imob_data_ram_state_imob"): b(rng.choice((1, 1, 2, 3, 4, 0))),
            ram("imob_data_ctl_key_nr_learn_imob"): b(rng.randint(0, 4)),
            ram("imob_key_wr_done"): b(rng.randint(0, 5)),
            ram("imob_sdr_ctr"): b(rng.choice((1, 2, 4, 5, rng.getrandbits(8)))),
            ram("ctr_imob_nvm_1"): b(rng.choice((0, 1, 2, 3, 0xFF))),
            ram("ctr_imob_nvm_2"): b(rng.choice((0, 1, 2, 3, 0xFF))),
            ram("imob_data_ram_ctr_lih_imob"): b(lih),
            ram("q_imob_seed_material"): seed, ram("imob_sdr_b5"): w(pin),
            ram("imob_lamp_code"): w(rng.choice((0, rng.getrandbits(16)))),
            ram("tq_mid_wr"): b(wr), ram("tq_mid_rd"): b(rng.choice(((wr + 1) & 0x1F, rng.getrandbits(5)))),
            "cal": c}


def subfn(rng):
    data = bytes((rng.getrandbits(8), rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, rng.getrandbits(8))))) + \
        bytes(rng.getrandbits(8) for _ in range(8))
    return {ram("kwp_req_ptr"): w(BUF), ram("kwp_buf_base"): w(BUF), BUF: data,
            ram("kwp_msg_len"): w(rng.choice((3, 3, 2, 4, rng.getrandbits(8))))}


TESTS = [Case("KWP_SID31_StartRoutineByLocalId", sid31, returns=(), runs=12000),
         Case("KWP_App_SubFunction_Dispatcher", subfn, returns=(), runs=4000)]
