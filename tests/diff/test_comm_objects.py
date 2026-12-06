"""asw/comm/comm_objects.c against comm_objects.a66.

The DAQ lists' pointer table at 0E18AH: 15 descriptors at 0E400H (16
bytes each), their +6 a list's bytes in 0E500H-0E5FFH; the active mask
random (none, all, or random bits). The CAN controller at 0EE00H-0EEFFH
is compared after the call (for the wipe its control register random
before), and XP1IC (IR clear: the connect enables
the interrupt, and a pending request would be taken).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f84c24a"

CAN = [(0xEE00, 0xEF00)]


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def objects(rng):
    tbl = b"".join(w(0xE400 + 16 * i) for i in range(15))
    desc = bytearray(rnd(rng, 15 * 16))
    for i in range(15):
        desc[16 * i + 6:16 * i + 8] = w(0xE500 + rng.randrange(0, 0xF0))
    lists = bytearray(rnd(rng, 0x100))
    for i in rng.sample(range(0x100), 40):
        lists[i] = rng.choice((0, 1, 2, 3))
    return {0xE18A: tbl, 0xE400: bytes(desc), 0xE500: bytes(lists), 0xE16C: rnd(rng, 0x1E),
            ram("ccp_daq_active_mask"): w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
            "XP1IC": rng.choice((0, 0x40)) | rng.getrandbits(6)}


def wipe(rng):
    return {"R12": 0xE300, 0xE300: rnd(rng, 8), 0xEE00: rnd(rng, 2)}


TESTS = [Case("CCP_Connect_ArmCanObjects", objects, returns=("XP1IC",), memory=CAN, runs=300),
         Case("CCP_Rebuild_CanDaqObjects", objects, returns=("XP1IC",), memory=CAN, runs=300),
         Case("CAN_wipe_recurring_msg_obj_from_buffer_", wipe, returns=("XP1IC",), memory=CAN, runs=100)]
