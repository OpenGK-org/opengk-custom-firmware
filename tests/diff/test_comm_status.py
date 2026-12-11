"""asw/comm/comm_status.c against the assembly it replaced (comm_status.a66).

KWP_SID17_ReadStatusOfDTC (far): the request's length 3 or not, its mask
(a DTC code) one of the calibration's in most runs, 0, FF00H or random; kwp_dtc_mem_sel 0, 1 or else (then the DTC is
the index R6 brings, within the calibrated DTCs here, and the record is
the response buffer); the fault memories' ids and index lists within the
calibrated DTCs (beyond, the codes come from the code tables, which
differ between the images); the counting routines as they are.
DTC_Status_Proc_4 (far): a record in RAM, lv_conf_mis bit 4; the status
in RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "06cc08b"

REQ, BUF = 0xE300, 0xE340
# DTC codes of the calibration's table (5230H + 22 k: 0, +2, +4), which the
# counting routines look for
CODES = (0x123, 0x122, 0x121, 0x335, 0x113, 0x112, 0x1134, 0x262, 0x261, 0x301, 0x700, 0x532, 0x533)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sid17(rng):
    m = rng.choice(CODES + CODES + (0, 0xFF00, 0x4000, 0x0001, 0x00FF, rng.getrandbits(16)))
    return {"R6": rng.choice((rng.randint(0, 0x65), 0xFF)) | rng.getrandbits(8) << 8,
            ram("kwp_req_ptr"): w(REQ), ram("kwp_buf_base"): w(BUF),
            REQ: m.to_bytes(2, "big"), BUF: bytes(rng.getrandbits(8) for _ in range(24)),
            ram("kwp_msg_len"): w(rng.choice((3, 3, 3, 2, 4))),
            ram("kwp_dtc_mem_sel"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))),
            ram("fmy_f_anz"): b(rng.randint(0, 5)), ram("fmy_s_f_anz"): b(rng.randint(0, 5)),
            0xC3DB: bytes(rng.randint(0, 0x65) for _ in range(8)),
            0xCE8C: bytes(rng.randint(0, 0x65) if j % 2 == 1 else rng.randint(0, 9) for j in range(0x14)),
            ram("lv_conf_mis"): w(rng.getrandbits(16))}


def proc4(rng):
    return {"R12": 0xE380, 0xE380: bytes(rng.getrandbits(8) for _ in range(14)),
            ram("lv_conf_mis"): w(rng.getrandbits(16))}


TESTS = [Case("KWP_SID17_ReadStatusOfDTC", sid17, returns=(), runs=8000),
         Case("DTC_Status_Proc_4", proc4, returns=("RL4",), runs=3000)]
