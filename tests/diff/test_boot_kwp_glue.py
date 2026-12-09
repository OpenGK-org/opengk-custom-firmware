"""bsw/boot_kwp_glue.c against the assembly it replaced (bootloader.a66).

The flag words random (kwp_comms_flags bits 11, 15; bl_mode_status_flags
bit 5). The programming session's restart: its callees (entering
programming, the default baud rate, the receive buffers' reset, the
application's KWP_Session_Setup) return at once and are watched, the
security grant runs. The channels' set-up: the channel 0, 1, 2 or random,
the handles 0-2 or random, the application's lookup (0A0418H) runs, the
pending flags' set and clear and the restart are stubbed and watched (the
handle). The dispatch: a service table in RAM (0C500H: 1-4 records of 8,
10 or 12 bytes at 0C520H, page 3, each serving a format 0-3, its handler
the application's Nop_dfc02, watched), kwp_record_fmt 0-3 or random, the
argument pair 0 or random (the application's permission gate, stubbed and
watched); page 0's permission check (216H) runs on the records' data.
The request's processing: the session state, the message length against
the buffer's limit, the counter against the P2 minimum, the NRC (0, 11H,
12H or random) random; the dispatch, the transport's transmit data and
send, the pending clear and the application's set-pending stubbed and
watched with their arguments; the response's buffer at 0C601H.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "443db87"       # last commit with the assembly version

_REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
with open(os.path.join(_REPO, "build", "out", "opengk01.syms.json")) as _f:
    HANDLER = json.load(_f)["Nop_dfc02"]
DESC, RECS = 0xC500, 0xC520


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def flags(rng):
    return {0xFD00: w(rng.getrandbits(16)), 0xFD04: w(rng.getrandbits(16)), 0xFD0A: w(rng.getrandbits(16)),
            0xE660: bytes(rng.getrandbits(8) for _ in range(4)),
            0xE78E: bytes([rng.choice((0, 1, 2, rng.getrandbits(8))), rng.choice((0, 1, 2, rng.getrandbits(8)))])}


def channels(rng):
    v = flags(rng)
    v["R12"] = rng.choice((0, 1, 2, rng.getrandbits(16)))
    return v


def dispatch(rng):
    v = flags(rng)
    n = rng.choice((1, 2, 3, 4))
    size = rng.choice((8, 10, 12))
    recs = bytearray(rng.getrandbits(8) for _ in range(size * 4 + 8))
    for k in range(n):
        p = size * k
        recs[p:p + 4] = (HANDLER & 0xFFFF).to_bytes(2, "little") + (HANDLER >> 16).to_bytes(2, "little")
        recs[p + 4] = rng.choice((k, rng.randrange(4)))
    desc = bytearray(rng.getrandbits(8) for _ in range(12))
    desc[1] = n
    desc[2] = size
    desc[8:12] = w(RECS & 0x3FFF) + w(RECS >> 14)
    v.update({DESC: bytes(desc), RECS: bytes(recs),
              0xE662: bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
              0xE661: bytes([rng.getrandbits(8)]),
              "R12": DESC & 0x3FFF, "R13": DESC >> 14,
              "R14": rng.choice((0, rng.getrandbits(16))), "R15": rng.choice((0, 0, rng.getrandbits(16)))})
    return v


def request(rng):
    v = flags(rng)
    v.update({0xE660: bytes([rng.choice((2, 2, 0, 3, rng.getrandbits(8)))]) + bytes(rng.getrandbits(8) for _ in range(3)),
              0xE548: w(rng.choice((2, 3, 0xFF, 0x100, rng.getrandbits(16)))),
              0xE546: w(rng.choice((0xFF, rng.getrandbits(16)))),
              0xE550: bytes(rng.getrandbits(8) for _ in range(4)),
              0xE552: w(0xC601),
              0xC600: bytes(rng.getrandbits(8) for _ in range(4)),
              0xE54A: w(rng.choice((0, 1, 0x19, 0x1A, rng.getrandbits(16)))),
              0xE54C: w(rng.choice((0xFFEE, 0xFFED, 5000, rng.getrandbits(16)))),
              0xE65E: bytes([rng.choice((0, 0x19, rng.getrandbits(8)))]),
              0xE661: bytes([rng.choice((0, 0x11, 0x12, 0x22, rng.getrandbits(8))), rng.getrandbits(8)]),
              0xE788: bytes(rng.getrandbits(8) for _ in range(6)),
              "R12": rng.getrandbits(16), "R13": rng.getrandbits(16)})
    return v


RESTART = ("BL_EnterProgrammingSession", "BL_Kline_InitBaud_Default", "KWP_Rx_Buffers_Reset", "KWP_Session_Setup")
CH = (("CommObj_SetPendingByHandle", 1), ("CommObj_ClearPendingFlagByHandle", 1),
      ("KWP_Init_ProgrammingSession", 0))
REQ_CALLEES = (("KWP_ServiceTable_Dispatch", 4), ("CommObj_Tp_SetTxData", 3), ("CommObj_Tp_Send", 3),
               ("CommObj_ClearPendingFlagByHandle", 1), ("KWP_CommObj_SetPending", 3))
TESTS = [Case("KWP_Init_ProgrammingSession", flags, returns=(), runs=500,
              watch=tuple((n, 0) for n in RESTART), stubs=RESTART),
         Case("KWP_Setup_CommChannels", channels, returns=(), runs=1500,
              watch=CH, stubs=tuple(n for n, _ in CH)),
         Case("KWP_ServiceTable_Dispatch", dispatch, returns=(), runs=2000,
              watch=(("KWP_Svc_Permission_Gate", 2), ("Nop_dfc02", 0)), stubs=("KWP_Svc_Permission_Gate", "Nop_dfc02")),
         Case("KWP_Process_Request", request, returns=(), runs=3000, watch=REQ_CALLEES,
              stubs=tuple(n for n, _ in REQ_CALLEES)),
         Case("?KWP_Helper_ed26", lambda rng: {0xE7CE: bytes(rng.getrandbits(8) for _ in range(4))},
              returns=("R4", "R5"), runs=100)]
