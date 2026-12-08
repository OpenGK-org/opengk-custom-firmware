"""bsw/boot_can.c against the assembly it replaced (bootloader.a66).

The loaders: page 0's templates (061CH-080BH) as the image has them or
random (the same in both images), the CAN register space (0EE00H-0EFFFH)
compared after. The mailbox status: the mailboxes' base in RAM, the handle
0-3 under a random high byte, the mailbox random, the result at
0C400H. The pending flag: the manager's descriptor (page 3, 0C300H, the
offset's page bits either way) pointing at 28-byte records at 0C400H or in
page 0 at 0400H (patched the same in both images), whose
+9 index a control block from 0C800H; the block's handle byte the handle or
not, its pending bit set or not.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "5b85635"     # last commit with the assembly version

CAN = [(0xEE00, 0xF000)]


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def templates(rng):
    if rng.random() < 0.5:
        return {}
    return {("linear", 0x061C): bytes(rng.getrandbits(8) for _ in range(0x1F0))}


def status(rng):
    base = rng.randrange(0xC200, 0xC380, 2)      # clear of the pointer (0C1AAH) and the result
    return {0xC1AA: w(base), base: bytes(rng.getrandbits(8) for _ in range(0x40 + 0x10 * 3)),
            "R12": rng.getrandbits(8) << 8 | rng.choice((0, 1, 2, 3)), "R13": 0xC400}


def pending(rng):
    h = rng.randrange(6)
    recs = bytearray(rng.getrandbits(8) for _ in range(28 * 8))
    subs = [rng.randrange(8) for _ in range(8)]
    for i, k in enumerate(subs):
        recs[28 * i + 9] = k
    blks = bytearray(rng.getrandbits(8) for _ in range(12 * 8))
    for k in range(8):
        blks[12 * k + 6] = rng.choice((h, h, rng.getrandbits(8)))
        blks[12 * k + 0x0B] = rng.getrandbits(8) | (2 if rng.random() < 0.6 else 0)
    v = {0xC1A6: w(0x0300 | rng.choice((0, 0x4000, 0xC000))), 0xC1A8: w(3),
         0xC1AC: w(0xC800), 0xC800: bytes(blks), "R12": rng.getrandbits(8) << 8 | h}
    if rng.random() < 0.5:          # the records in RAM, page 3
        v.update({0xC304: w(0x0400 | rng.choice((0, 0xC000))) + w(3), 0xC400: bytes(recs)})
    else:                           # in page 0 (over the tables there, the same in both images)
        v.update({0xC304: w(0x0400 | rng.choice((0, 0x4000, 0xC000))) + w(0), ("linear", 0x0400): bytes(recs)})
    return v


TESTS = [Case("BL_CAN2_ReloadMailboxCfg_EF00", templates, returns=(), memory=CAN, near=True, runs=50),
         Case("BL_CAN2_Init_CommObjects_0xEE00", templates, returns=(), memory=CAN, near=True, runs=50),
         Case("BL_CAN2_LoadMailboxCfg_EF00", templates, returns=(), memory=CAN, near=True, runs=50),
         Case("BL_CAN2_LoadMailboxCfg_EE00", templates, returns=(), memory=CAN, near=True, runs=50),
         Case("CommObj_ReadMailboxStatus", status, returns=(), runs=1000),
         Case("CommObj_ClearPendingFlagByHandle", pending, returns=(), runs=2000)]
