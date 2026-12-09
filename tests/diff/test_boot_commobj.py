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
from difftest import Case, USP                                 # noqa: E402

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


DATA, BUF, LENP = 0xC600, 0xC680, 0xC5F0


def segment(rng):
    """the segment routines: records of type 0/1 (receive/send), control
    blocks pointing at data in RAM (0C600H) or 0, their lengths small or
    random, their modes (the initial words' byte +4) 0, 1 or random,
    mailbox lengths random; the handle, lengths, pointer (0C680H or 0) and
    limit random around them; the sending's start (CommObj_Tp_BeginSend,
    assembly in both) runs"""
    v = manager(rng)
    recs = bytearray(v[RECS])
    for k in range(4):
        recs[28 * k] = rng.choice((0, 1, 0, 1, rng.getrandbits(8)))
    v[RECS] = bytes(recs)
    cbs = bytearray(v[CBS])
    init = bytearray(v[INIT])
    for k in range(4):
        cbs[12 * k:12 * k + 4] = w(rng.choice((DATA, DATA, 0))) + w(rng.choice((0, 4, 16, 0x0FFF, 0x1000,
                                                                              rng.getrandbits(16))))
        init[6 * k + 4] = rng.choice((0, 1, 0, 1, rng.getrandbits(8)))
    mbx = bytearray(v[MBX])
    for k in range(4):
        mbx[16 * k + 2:16 * k + 4] = w(rng.choice((0, 4, 8, 16, 40)))     # a copy stays in the buffers
    v.update({RECS: bytes(recs), CBS: bytes(cbs), INIT: bytes(init), MBX: bytes(mbx),
              DATA: bytes(rng.getrandbits(8) for _ in range(64)),
              BUF: bytes(rng.getrandbits(8) for _ in range(64)), LENP: w(rng.getrandbits(16)),
              "R12": rng.getrandbits(8) << 8 | rng.choice((0, 1, 2, 3, 4)),
              "R13": rng.choice((0, 2, 4, 16, rng.getrandbits(16))),
              "R14": rng.choice((0, 4, 8, 16, 0x0FFF, 0x1000, rng.getrandbits(16))),
              "R15": rng.choice((BUF, 0, rng.getrandbits(16)))})
    return v


def write(rng):
    v = segment(rng)
    v.update({"R14": rng.choice((0, 4, 8, 16, rng.getrandbits(6))), "R15": rng.choice((BUF, BUF, 0))})
    v[USP] = w(rng.choice((0, 4, 16, 40, 0xFFFF)))     # the fifth argument (the limit), on the user stack
    return v


def send(rng):
    v = segment(rng)
    v.update({"R13": rng.choice((0, 4, 8, 16, 40, rng.getrandbits(16))), "R14": rng.choice((BUF, 0))})
    return v


def submit(rng):
    v = segment(rng)
    v.update({"R13": rng.choice((BUF, 0)), "R14": LENP, "R15": rng.choice((0, 4, 16, 40, 0xFFFF))})
    return v


def frames(rng):
    """the frames: mailboxes' states 0 or random, sequence and position
    near their wraps, lengths 0-7, 8 or more, records' fill flag (+8) 1 or
    not, partners (+1) 0-3, tag lists' words random; the frame handed to
    the CAN2 channel (stubbed) compared byte by byte"""
    v = segment(rng)
    recs = bytearray(v[RECS])
    for k in range(4):
        recs[28 * k + 1] = rng.randrange(4)
        recs[28 * k + 8] = rng.choice((1, 0, rng.getrandbits(8)))
    mbx = bytearray(v[MBX])
    for k in range(4):
        mbx[16 * k + 4] = rng.choice((0, 0, 1, rng.getrandbits(8)))
        mbx[16 * k + 0x0A] = rng.randrange(5)
        mbx[16 * k + 0x0B] = rng.choice((0, 0x0E, 0x0F, rng.getrandbits(8)))
    cbs = bytearray(v[CBS])
    for k in range(4):
        cbs[12 * k + 4:12 * k + 6] = w(rng.choice((0, 2, 6, 14, 30, 38)))
    v.update({RECS: bytes(recs), MBX: bytes(mbx), CBS: bytes(cbs),
              "R12": rng.getrandbits(8) << 8 | rng.randrange(4),    # a record the test made
              "R13": rng.choice((0, 1, 5, 6, 7, 8, 13, 40, 0x0FFF, rng.getrandbits(16)))})
    return v


# the records' callbacks: a stub in RAM that stores R12 (what they get: the
# tag index or the handle; R13-R15 are their callers' leftovers) at 0C5C0H
# (+10H's) and at 0C5C2H (+18H's: a stub at 0C5B0H)
CB, CB_REGS, CB18 = 0xC5A0, 0xC5C0, 0xC5B0
CB_CODE = bytes([0xF6, 0xFC]) + CB_REGS.to_bytes(2, "little") + b"\xdb\x00"
CB18_CODE = bytes([0xF6, 0xFC]) + (CB_REGS + 2).to_bytes(2, "little") + b"\xdb\x00"


def machine(rng):
    """the state machines: the records' callbacks (+10H, +18H) the RAM stub,
    the mailboxes' states 0-10 or random, timers 0, 1, 2 or random, block
    sizes and separation times 0 or small, sent counts around them, the
    tags' mailboxes 0-3, the result byte the CAN2 poll returns (0C194H)
    random"""
    v = frames(rng)
    recs = bytearray(v[RECS])
    for k in range(4):
        recs[28 * k + 0x10:28 * k + 0x14] = w(CB) + w(0)
        recs[28 * k + 0x18:28 * k + 0x1C] = w(CB18) + w(0)
        recs[28 * k + 1] = rng.randrange(4)
    mbx = bytearray(v[MBX])
    for k in range(4):
        mbx[16 * k:16 * k + 2] = w(rng.choice((0, 1, 1, 2, rng.getrandbits(16))))
        mbx[16 * k + 4] = rng.choice(list(range(11)) + [rng.getrandbits(8)])
        mbx[16 * k + 5] = rng.choice((0, 1, 2, rng.getrandbits(8)))
        mbx[16 * k + 6] = rng.choice((0, 0, 5, rng.getrandbits(8)))
        mbx[16 * k + 9] = rng.choice((0, 1, 2, rng.getrandbits(8)))
        mbx[16 * k + 0x0E] = rng.getrandbits(8)
    tags = bytearray(v[TAGS])
    for k in range(5):
        tags[8 * k + 2] = rng.randrange(4)
    v.update({RECS: bytes(recs), MBX: bytes(mbx), TAGS: bytes(tags), CB: CB_CODE, CB18: CB18_CODE, CB_REGS: bytes(8),
              0xC194: bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
              "R12": rng.getrandbits(8) << 8 | rng.randrange(5)})
    return v


SM = dict(watch=(("CommObj_Tp_BuildConsecFrame", 1), ("CommObj_Tp_OnRxFrame", 1), ("CommObj_Tp_TxStateMachine", 1)),
          stubs=("CommObj_Tp_BuildConsecFrame", "CommObj_Tp_OnRxFrame"))
TX = dict(watch=(("BL_CAN2_Tx_Dispatch", "R14", "R13", "bytes", 3),), stubs=("BL_CAN2_Tx_Dispatch",))
TESTS = [Case("CommObj_Manager_Init", init, returns=(), runs=1500),
         Case("CommObj_Tp_SetTxData", segment, returns=("RL4",), runs=2000),
         Case("CommObj_Tp_Send", send, returns=("RL4",), runs=3000),
         Case("CommObj_Tp_SubmitSegment", submit, returns=("RL4",), runs=3000),
         Case("CommObj_Tp_WriteSegment", write, returns=("RL4",), runs=3000),
         Case("CommObj_Tp_BeginSend", frames, returns=("RL4",), runs=3000, **TX),
         Case("CommObj_Tp_BuildConsecFrame", frames, returns=(), runs=3000, **TX),
         Case("CommObj_Tp_SendFrame", frames, returns=(), runs=2000, **TX),
         Case("CommObj_Tp_TxStateMachine", machine, returns=(), runs=4000, **SM),
         Case("CommObj_Tp_Dispatch", machine, returns=(), runs=3000, **SM),
         Case("CommObj_Service_All", machine, returns=(), runs=3000, **SM),
         Case("CommObj_SetPendingByHandle", pending, returns=("RL4",), runs=2000),
         Case("?CommObj_Helper1", manager, returns=(), runs=500),
         Case("?CommObj_Helper2", manager, returns=(), runs=100)]
