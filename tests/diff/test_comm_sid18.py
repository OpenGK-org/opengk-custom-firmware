"""asw/comm/comm_sid18.c against the assembly it replaced (comm_sid18.a66).

KWP_SID18_ReadDTCByStatus (far): the request's length 4 or not, its
filter one of 00H-03H, FAH, FBH or random, its group 0, FF00H or random;
kwp_dtc_mem_sel 0, 1 or else; the counts 0-5 and the fault memories' ids within
the calibrated DTCs (beyond, the codes come from the code tables, which
differ between the images); the buffer's limit small enough to cut the
list short.
KWP_GetDTCRecordByStatus (far): a filter 0-6 or random, an index or FFH,
the count in R6 and the DTC in R7 for kwp_dtc_mem_sel neither 0 nor 1; RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3d49f8c"

REQ, BUF = 0xE300, 0xE340


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def memories(rng):
    return {ram("kwp_dtc_mem_sel"): b(rng.choice((0, 0, 1, 1, 2, rng.getrandbits(8)))),
            ram("fmy_f_anz"): b(rng.randint(0, 5)), ram("fmy_s_f_anz"): b(rng.randint(0, 5)),
            ram("nr_dtc_stored"): b(rng.randint(0, 5)),
            0xC3DB: bytes(rng.randint(0, 0x65) for _ in range(8)),
            0xC441: bytes(rng.randint(0, 0x65) for _ in range(8)),
            # the second fault memory's ids (0CE8CH + 2 i) and the index list Get_DTC_Record_1
            # reads by them (0CE8DH + 2 k), within the calibrated DTCs
            0xCE8C: bytes(rng.randint(0, 0x65) for _ in range(0xCE)),
            ram("lv_conf_mis"): w(rng.getrandbits(16))}


def sid18(rng):
    f = rng.choice((0, 0, 1, 2, 2, 3, 0xFA, 0xFA, 0xFB, rng.getrandbits(8)))
    g = rng.choice((0, 0, 0, 0xFF00, 0xFF00, 0x00FF, 0xFF01, rng.getrandbits(16)))
    return {**memories(rng),
            "R6": rng.getrandbits(16), "R7": rng.getrandbits(16),
            ram("kwp_req_ptr"): w(REQ), ram("kwp_buf_base"): w(BUF),
            REQ: bytes([f]) + g.to_bytes(2, "big"), BUF: bytes(rng.getrandbits(8) for _ in range(24)),
            ram("kwp_msg_len"): w(rng.choice((4, 4, 4, 4, 3, 5))),
            ram("kwp_buf_limit"): w(rng.choice((rng.randint(0, 20), 0x100)))}


def record(rng):
    return {**memories(rng),
            "R12": BUF, "R13": rng.choice((0, 3, 5, rng.randint(0, 6), rng.getrandbits(16))),
            # the index FFH or within the lists set here, its high byte random
            "R14": rng.choice((0xFF, rng.randint(0, 5), rng.randint(0, 7))) | rng.choice((0, rng.getrandbits(8))) << 8,
            "R6": rng.randint(0, 0x0F) | rng.getrandbits(8) << 8,
            "R7": rng.randint(0, 0x65) | rng.getrandbits(8) << 8,
            BUF: bytes(rng.getrandbits(8) for _ in range(4))}


TESTS = [Case("KWP_SID18_ReadDTCByStatus", sid18, returns=(), runs=8000),
         Case("KWP_GetDTCRecordByStatus", record, returns=("RL4",), runs=6000)]
