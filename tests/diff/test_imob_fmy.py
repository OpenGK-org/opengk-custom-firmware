"""asw/imob/imob_fmy.c against the assembly it replaced (imob_fmy.a66,
imob_smartra_2.a66 and imob_smartra_3.a66).

SMARTRA_auth_protocol_sm (far, from the task table). The protocol step 0-10
or random (the switch's range and both sides of it); the communication
error inputs (smartra_comms_status bits 13-15, the response error bit)
mostly clear, ans_err_com_imob 0-3 or random, the attempt counter around
3, lv_fmy_imob bit 11 either way; the negative response's code
(smartra_tx_len) 1-4, 11h-17h or random in step 8; the key slot to write
0-3; the activation delay 0 or not. As for imob_smartra_5's test:
the frame received bit (smartra_comms_status bit 12) mostly set; the
frame's type 2, 3, 5, 0Ah or random and its bytes the echo (06h), the
NAK (15h with 04h or not), the "MIKR" signature, a key starting FF FF FF,
or random, with one bit off in some runs. The four key
slots at 0CA0CH erased, equal to the frame's key, one byte off, or
random; the RAM state 1, 2, 4 or random, the key state 0-3; the fast-key
gate's inputs (imob_bw bit 4, imob_learn_act, lv_fmy_imob bit 9, the counter
on its limit 20h) either way; the send timer on its limits 7/8 and
0Bh/0Ch; the response bytes matching the expected ones (c2a0-c2a3 XOR
0Eh, ca24-ca26) all, all but one, or random; the event ring's indexes
equal or one apart (and at the wrap).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4308af7"     # last commit with the assembly version

FRAME = ("smartra_frame_buf", "smartra_tx_cmd", "smartra_tx_len", "smartra_tx_seed", "smartra_tx_sdr0")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pick(rng, *xs):
    return rng.choice(xs + (rng.getrandbits(8),))


def inputs(rng):
    v = {}
    st = rng.choice((0, 1, 2, 3, 4, 4, 4, 5, 6, 6, 7, 7, 8, 8, 9, 10, rng.getrandbits(8)))
    v[ram("smartra_proto_step")] = b(st)
    cs = rng.getrandbits(16) | (0x1000 if rng.random() < 0.85 else 0)
    if rng.random() < 0.8:
        cs &= 0x1FFF
    v[ram("smartra_comms_status")] = w(cs)
    typ = pick(rng, 2, 3, 5, 5, 5, 0x0A)
    body = rng.choice(([6, rng.getrandbits(8)], [0x15, 4], [0x15, rng.getrandbits(8)],
                       [0x4D, 0x49, 0x4B, 0x52], [0x4D, 0x49, 0x4B, 0x52], [0xFF, 0xFF, 0xFF, rng.getrandbits(8)],
                       [rng.getrandbits(8) for _ in range(4)]))
    body = (body + [rng.getrandbits(8) for _ in range(4)])[:4]
    if rng.random() < 0.3:
        # one byte of the signature off
        body[rng.randrange(4)] ^= 1 << rng.randrange(8)
    key = body
    # the key slots: erased, the frame's key, one byte off, or random
    slots = b""
    for _ in range(4):
        r = rng.random()
        if r < 0.3:
            s = [0xFF] * 4
        elif r < 0.5:
            s = list(key)
        elif r < 0.7:
            s = list(key)
            s[rng.randrange(4)] ^= 1 << rng.randrange(8)
        elif r < 0.8:
            s = [0xFF] * 4
            s[rng.randrange(4)] = rng.getrandbits(8)
        else:
            s = [rng.getrandbits(8) for _ in range(4)]
        slots += bytes(s)
    v[0xCA0C] = slots
    # the response check: c2a0^r0 == 0Eh, c2a1^r1 == ca24, c2a2^r2 == ca25, c2a3^r3 == ca26
    c2a = [rng.getrandbits(8) for _ in range(4)]
    exp = [0x0E, rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)]
    if st == 6 and rng.random() < 0.6:
        body = [c ^ e for c, e in zip(c2a, exp)]
        if rng.random() < 0.4:
            i = rng.randrange(4)
            body[i] ^= 1 << rng.randrange(8)
    for n, x in zip(FRAME, [typ] + body):
        v[ram(n)] = b(x)
    for i in range(4):
        v[ram("imob_c2a0") + i] = b(c2a[i])
    v[ram("q_imob_resp_key")] = bytes(exp[1:])
    v[ram("imob_data_ram_state_imob")] = b(pick(rng, 1, 1, 2, 2, 4))
    v[ram("key_state_imob")] = b(pick(rng, 0, 1, 2, 2, 3))
    v[ram("imob_learn_act")] = b(pick(rng, 0, 0))
    v[ram("imob_data_ram_ctr_key_fast_imob")] = b(pick(rng, 0, 0x1F, 0x20, 0x21))
    v[ram("smartra_send_req")] = b(pick(rng, 7, 8, 0x0B, 0x0C))
    if st == 8:
        body[1] = pick(rng, 1, 2, 3, 4, 0x11, 0x14, 0x17, 0x10, 0x18)
    for n, x in zip(FRAME, [typ] + body):
        v[ram(n)] = b(x)
    for n in ("imob_bw", "lv_fmy_imob", "sched_flags"):
        v[ram(n)] = w(rng.getrandbits(16))
    v[ram("lv_err_com_resp_imob")] = w(rng.getrandbits(16) & (0xFFFF if rng.random() < 0.3 else 0xFFFE))
    v[ram("ans_err_com_imob")] = b(pick(rng, 0, 0, 0, 1, 2, 3))
    v[ram("imob_auth_state")] = b(pick(rng, 0, 2, 3, 3, 4))
    v[ram("imob_key_wr_idx")] = b(rng.choice((0, 1, 2, 3)))
    v[ram("imob_resp_ready")] = b(pick(rng, 0, 1))
    wr = rng.choice((30, 31, rng.getrandbits(5)))
    v[ram("tq_mid_wr")] = b(wr)
    v[ram("tq_mid_rd")] = b(rng.choice(((wr + 1) & 31, (wr + 2) & 31, wr)))
    for n in ("imob_resp_len", "imob_resp_seed", "imob_resp_b0", "imob_resp_b1",
              "imob_tx_src0", "imob_tx_src1", "imob_tx_src2", "imob_tx_src3"):
        v[ram(n)] = b(rng.getrandbits(8))
    return v


TESTS = [Case("SMARTRA_auth_protocol_sm", inputs, returns=(), runs=6000)]
