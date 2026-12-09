"""bsw/boot_commobj.c against the assembly it replaced (bootloader.a66).

A manager descriptor in RAM (0C300H, page 3, its offset's page bits either
way): 0-4 mailboxes, 1-4 records of 28 bytes at
0C340H (type 0, 1 or random, control block 0-3), 1-4 control blocks, their
initial words at 0C400H, a tag list at 0C440H, the mailboxes at 0C480H and
the control blocks at 0C500H (random before). The mailboxes' set-up
(CommObj_InitMailboxByHandle, assembly in both) runs. The pending flag: the
handle 0-3 under a random high byte, the control block's state 0, 1, 2, 3
or random, its tag the handle or not.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "0813045"     # last commit with the assembly version

DESC, RECS, INIT, TAGS, MBX, CBS = 0xC300, 0xC340, 0xC400, 0xC440, 0xC480, 0xC500


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def lin(a):
    return w(a & 0x3FFF) + w(a >> 14)


def manager(rng):
    recs = bytearray(rng.getrandbits(8) for _ in range(28 * 4))
    for k in range(4):
        recs[28 * k] = rng.choice((0, 1, rng.getrandbits(8)))
        recs[28 * k + 9] = rng.randrange(4)
    desc = bytes([rng.randrange(5), rng.randrange(1, 5), 0, rng.randrange(1, 5)]) + lin(RECS) + lin(TAGS) \
        + lin(INIT) + w(MBX) + w(CBS)
    tags = bytearray(rng.getrandbits(8) for _ in range(40))
    for k in range(5):
        tags[2 + 8 * k] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
    cbs = bytearray(rng.getrandbits(8) for _ in range(48))
    for k in range(4):
        cbs[12 * k + 0x0B] = rng.choice((0, 1, 2, 3, 5, rng.getrandbits(8)))
        cbs[12 * k + 6] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
    v = {DESC: desc, RECS: bytes(recs), INIT: bytes(rng.getrandbits(8) for _ in range(32)), TAGS: bytes(tags),
         MBX: bytes(rng.getrandbits(8) for _ in range(64)), CBS: bytes(cbs),
         0xC1A6: w((DESC & 0x3FFF) | rng.choice((0, 0x4000))) + w(3), 0xC1AA: w(MBX) + w(CBS)}
    return v


def init(rng):
    v = manager(rng)
    v.update({"R12": (DESC & 0x3FFF) | rng.choice((0, 0x4000, 0xC000)), "R13": 3,
              0xC1A6: bytes(rng.getrandbits(8) for _ in range(8))})     # set by the call
    return v


def pending(rng):
    v = manager(rng)
    v["R12"] = rng.getrandbits(8) << 8 | rng.choice((0, 1, 2, 3))
    return v


TESTS = [Case("CommObj_Manager_Init", init, returns=(), runs=1500),
         Case("CommObj_SetPendingByHandle", pending, returns=("RL4",), runs=2000),
         Case("?CommObj_Helper1", manager, returns=(), runs=500),
         Case("?CommObj_Helper2", manager, returns=(), runs=100)]
