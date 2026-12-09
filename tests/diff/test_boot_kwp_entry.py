"""bsw/boot_kwp_entry.c against the assembly it replaced (bootloader.a66).

The flag words (kwp_comms_flags, kwp_prog_flags, bl_mode_status_flags: bit
5 the bootloader's objects or the application's table at 0A0418H) random;
the session state 0, 2, 1 or random; the timing counter, P2 threshold and
P3 (around 0FFEEH) random or near each other; the request at 0C600H (its
SID byte before it), the message length 2 or random, the handles and the
record format random. SID 10H: page 0's session list (604H: count, 608H:
page:offset) patched to 4 types in RAM at 0C580H, the request one of them
or not. The heavier callees return at once and are watched with the
arguments they take (the registers past those are their callers'
leftovers): the transport's segment submit and transmit data, the pending
flag, the programming session's set-up, the service dispatch, entering
programming, and the application's KWP_CommObj_SetPending (0A041CH);
the pending flag's clear (it writes where random descriptors say). The
application's handle lookup (0A0418H, Normalize_S32 by its label: a stub
would return its own address's low byte as the handle), the mailbox status
(the mailboxes at 0C480H, the handle 0-2 under a random high byte) and the
security grant run.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "8b75c61"       # last commit with the assembly version

REQ, TYPES, MAILBOXES = 0xC600, 0xC580, 0xC480


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    types = bytes(rng.choice((0x81, 0x85, 0x82, 0x86, rng.getrandbits(8))) for _ in range(4))
    t = rng.randrange(4)
    p3 = rng.choice((0xFFEE, 0xFFED, 0xFFEF, 5000, 60000, rng.getrandbits(16)))
    timer = rng.choice((0, 1, p3, p3 + 1, p3 - 1, rng.getrandbits(16))) & 0xFFFF
    req = bytes([rng.choice((types[t], 0x3E, 0x80, rng.getrandbits(8))),
                 rng.choice((0x80, rng.getrandbits(8)))]) + bytes(rng.getrandbits(8) for _ in range(6))
    return {0xFD00: w(rng.getrandbits(16)), 0xFD04: w(rng.getrandbits(16)),
            0xFD0A: w(rng.getrandbits(16)),
            0xE660: bytes([rng.choice((0, 2, 2, 1, 3, rng.getrandbits(8)))]),
            0xE54A: w(timer), 0xE54C: w(p3),
            0xE65C: bytes(rng.getrandbits(8) for _ in range(4)),     # idx, unlocked, P2 thresholds
            0xE65F: bytes([rng.choice((0, 1, 2, timer + 1 & 0xFF, rng.getrandbits(8)))]),
            0xE550: w(REQ), 0xE552: w(rng.getrandbits(16)), 0xE546: w(rng.getrandbits(16)),
            REQ - 1: bytes([rng.getrandbits(8)]) + req,
            0xE548: w(rng.choice((2, 2, 3, rng.getrandbits(16)))),
            0xE558: bytes([rng.choice((0x3E, rng.getrandbits(8))), rng.choice((0x80, rng.getrandbits(8)))]),
            0xE661: bytes(rng.getrandbits(8) for _ in range(2)),
            0xE788: bytes(rng.getrandbits(8) for _ in range(8)),
            TYPES: types,
            ("linear", 0x604): bytes([rng.choice((0, 1, 4, 4, 4))]),
            ("linear", 0x608): w(TYPES & 0x3FFF) + w(TYPES >> 14),
            0xC1AA: w(MAILBOXES), MAILBOXES: bytes(rng.getrandbits(8) for _ in range(0x40)),
            "R12": rng.choice((0, 1, 2, rng.getrandbits(8) << 8 | rng.choice((0, 1, 2)))),
            "R13": rng.getrandbits(16)}


CALLEES = (("CommObj_Tp_SubmitSegment", 4), ("CommObj_Tp_SetTxData", 3), ("CommObj_SetPendingByHandle", 1),
           ("KWP_Init_ProgrammingSession", 0), ("KWP_ServiceTable_Dispatch", 4),
           ("BL_EnterProgrammingSession", 0), ("KWP_CommObj_SetPending", 3),
           ("CommObj_ClearPendingFlagByHandle", 1))
W = dict(watch=CALLEES, stubs=tuple(n for n, _ in CALLEES))
TESTS = [Case(f, inputs, returns=r, runs=2000, **W)
         for f, r in (("KWP_BL_SID_10_StartDiagnosticSession", ()), ("KWP_Dispatch_TesterPresentProg", ()),
                      ("KWP_CommObj_GetStatusClass", ("RL4",)), ("KWP_Comm_ResetRxChannels", ()),
                      ("KWP_Enter_StandardSession", ()), ("KWP_Enter_ProgrammingSession", ()),
                      ("KWP_Response_Flush", ()))]
