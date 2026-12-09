"""bsw/boot_commobj.c against the assembly it replaced (bootloader.a66).

A manager descriptor in RAM (0C300H, page 3, its offset's page bits either
way): 0-4 mailboxes, 1-4 records of 28 bytes at
0C340H (type 0, 1 or random, control block 0-3), 1-4 control blocks, their
initial words at 0C400H, a tag list at 0C440H, the mailboxes at 0C480H and
the control blocks at 0C500H (random before). The mailboxes' set-up
(CommObj_InitMailboxByHandle) runs. The pending flag: the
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
# the receive's callbacks: one RAM stub per slot (+10H, +14H, +18H), each
# counting its calls in a word at 0C5C2H on (their R12 was the CAN2 read's
# leftover in the asm on most paths)
RXCB = {0x10: 0xC5A0, 0x14: 0xC5B0, 0x18: 0xC5D0}


def counter(at):
    a = at.to_bytes(2, "little")
    return b"\xf2\xf4" + a + b"\x06\xf4\x01\x00" + b"\xf6\xf4" + a + b"\xdb\x00"


RXCODE = {stub: counter(0xC5C2 + 2 * k) for k, stub in enumerate(RXCB.values())}


def received(rng):
    """the receive: the tags' CAN2 channel words controller 1, objects 2/3
    (0EF20H, 0EF30H), the objects' frames: their lengths 0-15 (8 mostly),
    data byte 0 a protocol control nibble 0-3 (or random) over a sequence
    number near the mailbox's, the length and separation time bytes around
    their bounds; the mask (the tag's +4) and the mailboxes' and control
    blocks' message ids, tags and states set to match often; control
    blocks' buffers in RAM (0C600H), their sizes and positions small or
    random; the bootloader's own CAN2 routines (bl_mode_status_flags bit
    5) running; the flow controls sent (CommObj_Tp_SendFrame) handed to the
    stubbed CAN2 channel and compared"""
    v = machine(rng)
    for k in (0xC5A0, 0xC5C0, 0xC5D0):
        v.pop(k, None)
    v.update(RXCODE)
    v[0xC5C2] = bytes(6)
    recs = bytearray(v[RECS])
    for k in range(4):
        for slot, stub in RXCB.items():
            recs[28 * k + slot:28 * k + slot + 4] = w(stub) + w(0)
        recs[28 * k + 1] = rng.randrange(4)     # a partner past the records: a random callback
        recs[28 * k + 8] = rng.choice((0, 1, 1, rng.getrandbits(8)))
    tags = bytearray(v[TAGS])
    arb, mids = {}, {}
    for k in range(5):
        obj = rng.choice((2, 3))
        tags[8 * k:8 * k + 2] = w(0x0100 | obj)
        tags[8 * k + 4:8 * k + 8] = w(rng.choice((0xFFFF, 0x00FF, 0x000F, rng.getrandbits(16)))) + w(rng.getrandbits(16))
    can = bytearray(rng.getrandbits(8) for _ in range(0x20))
    for o in range(2):
        a = rng.getrandbits(16)
        can[16 * o + 2:16 * o + 4] = w(a)
        w0 = ((((a << 8) & 0xFFFF) >> 5) + (a >> 13)) & 0xFFFF
        arb[2 + o] = w0
        can[16 * o + 6] = rng.choice((8, 8, 8, 0, 1, 2, 3, 7, 9, 15, rng.randrange(16))) << 4 | rng.randrange(16)
        pci = rng.choice((0, 1, 2, 3, 0, 1, 2, 3, rng.randrange(16)))
        can[16 * o + 7] = pci << 4 | rng.choice((0, 1, 2, 7, 8, rng.randrange(16)))
        can[16 * o + 8] = rng.choice((0, 1, 2, 5, 7, 8, 9, 20, 40, rng.getrandbits(8)))
        can[16 * o + 9] = rng.choice((0, 1, 5, 0x7F, 0x80, 0xF0, 0xF1, 0xF5, 0xF9, 0xFA, rng.getrandbits(8)))
    mbx = bytearray(v[MBX])
    cbs = bytearray(v[CBS])
    for k in range(4):
        t = rng.randrange(5)
        mid = (arb[tags[8 * t] & 3 or 2] & int.from_bytes(tags[8 * t + 4:8 * t + 6], "little")) & 0xFF \
            if rng.random() < 0.7 else rng.getrandbits(8)
        mbx[16 * k + 2:16 * k + 4] = w(rng.choice((0, 5, 8, 13, 20, 40, rng.getrandbits(16))))
        mbx[16 * k + 4] = rng.choice((5, 9, 0x0A, 5, 9, 0x0A, 3, rng.getrandbits(8)))
        mbx[16 * k + 7] = mid
        mbx[16 * k + 8] = rng.choice((0, 0, 0, rng.getrandbits(8)))
        mbx[16 * k + 0x0A] = rng.choice((t, t, rng.getrandbits(8)))
        mbx[16 * k + 0x0B] = rng.choice((0, 1, 2, 7, 0x0F, rng.getrandbits(8)))
        mbx[16 * k + 0x0E] = rng.getrandbits(8)
        cbs[12 * k:12 * k + 6] = w(DATA) + w(rng.choice((0, 4, 8, 20, 40, 0x0FFF))) + w(rng.choice((0, 1, 5, 8, 20, 33, 40)))
        cbs[12 * k + 6] = rng.choice((0, 1, 2, 3, rng.getrandbits(8)))
        cbs[12 * k + 7] = rng.choice((mid, mid, rng.getrandbits(8)))
        cbs[12 * k + 8] = rng.choice((t, t, rng.getrandbits(8)))
        cbs[12 * k + 0x0A] = rng.choice((0, 0, 1, rng.getrandbits(8)))
        cbs[12 * k + 0x0B] = rng.choice((0, 0, 1, 1, 3, rng.getrandbits(8)))
    i = rng.randrange(5)
    if rng.random() < 0.6:
        # crafted: tag i's mailbox and its control block expect this frame
        m = rng.randrange(4)
        tags[8 * i + 2] = m
        o = tags[8 * i] - 2
        mid = (arb[2 + o] & int.from_bytes(tags[8 * i + 4:8 * i + 6], "little")) & 0xFF
        c = recs[28 * m + 9]
        mbx[16 * m + 7], mbx[16 * m + 8], mbx[16 * m + 0x0A] = mid, 0, i
        cbs[12 * c + 7], cbs[12 * c + 8] = mid, i
        cbs[12 * c + 0x0B] = rng.choice((0, 0, 1))
        cbs[12 * c + 6] = rng.choice((m, m, rng.randrange(4)))
        total = rng.choice((5, 8, 13, 20, 40))
        mbx[16 * m + 2:16 * m + 4] = w(total)
        cbs[12 * c + 4:12 * c + 6] = w(max(0, total - rng.choice((0, 1, 3, 6, 7, 8, 9, 15))))
        cbs[12 * c + 2:12 * c + 4] = w(rng.choice((total, total, 40, 4)))
        mbx[16 * m + 0x0B] = rng.choice((0, 1, 0x0F, 5))
        if rng.random() < 0.7:          # the sequence number it expects
            can[16 * o + 7] = can[16 * o + 7] & 0xF0 | mbx[16 * m + 0x0B] & 0x0F
        mbx[16 * m + 5] = rng.choice((0, 0, 1, 2, 3))
        mbx[16 * m + 9] = rng.choice((0, 1, 2, 0xFF, 0xFF))
        mbx[16 * m + 4] = rng.choice((0x0A, 0x0A, 9, mbx[16 * m + 4]))      # a consecutive frame's, or idle
        cbs[12 * c + 0x0A] = rng.choice((0, 0, 1))
        p_ = recs[28 * m + 1]
        if rng.random() < 0.5:          # the partner sending, awaiting a flow control
            mbx[16 * p_ + 4] = 5
    flags = rng.getrandbits(16) | 0x0020
    v.update({RECS: bytes(recs), TAGS: bytes(tags), MBX: bytes(mbx), CBS: bytes(cbs), 0xEF20: bytes(can),
              0xFD0A: w(flags), 0xC1A0: bytes([0]),
              "R12": rng.getrandbits(8) << 8 | i})
    return v


# 0C192H: the CAN2 read's buffer pointer, the caller's stack frame
RX = dict(ram_mask=[(0xC192, 0xC194)], watch=(("BL_CAN2_Tx_Dispatch", "R14", "R13", "bytes", 3), ("CommObj_Tp_BuildConsecFrame", 1)),
          stubs=("BL_CAN2_Tx_Dispatch", "CommObj_Tp_BuildConsecFrame"))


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
         Case("CommObj_Tp_OnRxFrame", received, returns=(), runs=6000, **RX),
         Case("CommObj_SetPendingByHandle", pending, returns=("RL4",), runs=2000),
         Case("?CommObj_Helper1", manager, returns=(), runs=500),
         Case("?CommObj_Helper2", manager, returns=(), runs=100)]
