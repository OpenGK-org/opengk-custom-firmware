"""bsw/boot_can2_obj.c against the assembly it replaced (bootloader.a66).

The channel (0C197H) 0-3 or random, the object (0C198H) 0-4 or random,
the data's pointer (0C192H) at 0C400H (random bytes), the length, the
flags and results (0C194H-0C1A1H) random; both CAN controllers' registers
and objects (0EE00H-0EFFFH) random, 0EF00H's bus-off bit and the objects'
control bits (TXRQ 1000H, NEWDAT 0200H) set or not, compared after (the
TXRQ pairs left out: the simulator clears them as a frame goes out, so
they depend on the call's length). The bus-off recovery's two loaders run
(page 0's templates).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "05c944f"     # last commit with the assembly version

CAN = [(0xEE00, 0xF000)]
TXRQ = {base + 0x10 * k + 1: 0x30 for base in (0xEE00, 0xEF00) for k in range(16)}


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    can = bytearray(rng.getrandbits(8) for _ in range(0x200))
    if rng.random() < 0.6:
        can[0x101] &= 0x7F          # 0EF00H: not bus off
    v = {0xEE00: bytes(can),
         0xC192: w(0xC400),
         0xC194: bytes(rng.getrandbits(8) for _ in range(4)),
         0xC196: bytes([rng.choice((0, 1, 8, 9, rng.getrandbits(8)))]),
         0xC197: bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         0xC198: w(rng.choice((0, 1, 2, 3, 4, 1, 2, 3, rng.getrandbits(16)))),
         0xC19A: bytes(rng.getrandbits(8) for _ in range(4)),
         0xC19E: bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         0xC1A0: bytes([rng.choice((0, 0, 1, rng.getrandbits(8))), rng.choice((0, 1, rng.getrandbits(8)))]),
         0xC400: bytes(rng.getrandbits(8) for _ in range(8))}
    return v


TESTS = [Case(f, inputs, returns=(), runs=1500, memory=CAN, memory_mask=TXRQ)
         for f in ("BL_CAN2_Tx_SetupMsgObj", "BL_CAN2_Rx_ReadMsgObj", "BL_CAN2_Poll_Status")]
