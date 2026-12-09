"""bsw/boot_kwp_tick.c against the assembly it replaced (bootloader.a66:
KWP_Session_Tick and the blocks it ran on into).

The flag words (bl_prog_comm_flags, kwp_comms_flags, bl_mode_status_flags)
random, or random with the bits that pick a path set (no request, a
response under way, a request received; random flags rarely reach the
deeper ones); the record format 81H or random; the timing counter around
the thresholds (15H, 19H, 32H, 12CH, 5000); the protocol state 1, 8 or
random; the request's echo (0E76AH-0E76CH: the PCI's top bits and the state
timers 10H, 11H, 0FFH or random); the receive pointers equal or not; the
SID 81H or random; the message 1-20 bytes (0 or past the byte counter
would copy forever, in both), the request at 0C640H, the copy at 0C6C0H,
the buffer's base at 0C600H; the session type through page 0's table
(patched to RAM, as in test_boot_kwp_timing). The services' dispatch, the
programming session's restart and the deferred response's state machine
return at once and are watched; the responses are built (their buffer at
0C600H), the K-line's rate is set (page 0's own channel table), the
application's hooks (0A0420H, 0A0424H: Nops) run.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "afeec0c"       # last commit with the assembly version

TYPES = 0xC580


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    idx = rng.randrange(4)
    types = bytes(rng.choice((0x81, 0x82, 0x85, rng.getrandbits(8))) for _ in range(4))
    pc, kc = rng.getrandbits(16), rng.getrandbits(16)
    profile = rng.choice(("random", "idle", "responding", "request"))
    if profile != "random":
        pc &= ~1                                    # not a restart
    if profile == "idle":                           # no request: the pending response's timeouts
        pc &= ~(1 << 15 | 1 << 9)
        kc |= 1 << 7
    elif profile == "responding":                   # a response under way
        pc = pc & ~(1 << 14 | 1 << 11) | rng.choice((1 << 15, 1 << 9, 1 << 15 | 1 << 9))
        kc = kc | 1 << 11
        if rng.random() < 0.7:
            kc &= ~(1 << 10)
    elif profile == "request":                      # a request received
        pc = pc & ~(1 << 11) | 1 << 14 | 1 << 15
    rd = rng.getrandbits(8)
    return {0xFD00: w(kc), 0xFD02: w(pc), 0xFD0A: w(rng.getrandbits(16)),
            0xE54A: w(rng.choice((0x15, 0x16, 0x19, 0x1A, 0x32, 0x33, 0x12C, 0x12D, 5000, 5001,
                                  rng.getrandbits(16)))),
            0xE548: w(rng.randrange(1, 21)),
            0xE550: w(0xC640), 0xE552: w(0xC600),
            0xC600: bytes(rng.getrandbits(8) for _ in range(0x100)),
            0xE558: bytes([rng.choice((0x81, rng.getrandbits(8)))]),
            0xE661: bytes([rng.choice((0, 0, 0x22, rng.getrandbits(8))), rng.choice((0x81, rng.getrandbits(8)))]),
            0xE65C: bytes([idx]),
            0xE76A: bytes([rng.getrandbits(8), rng.choice((0x10, 0x11, 0xFF, rng.getrandbits(8))),
                           rng.choice((0x11, 0x10, rng.getrandbits(8)))]),
            0xE772: bytes(rng.getrandbits(8) for _ in range(4)),
            0xE77A: bytes(rng.getrandbits(8) for _ in range(2)) + w(0xC6C0),
            0xE77E: bytes([rd, rd if rng.random() < 0.7 else rng.getrandbits(8)]),
            0xE780: bytes([rng.getrandbits(8), rng.randrange(1, 21), rng.choice((1, 8, 1, 8, rng.getrandbits(8)))]),
            0xE785: bytes(rng.getrandbits(8) for _ in range(2)),
            0xE53C: w(0x0344), 0xE53E: w(0),
            TYPES: types,
            ("linear", 0x614): w(TYPES & 0x3FFF) + w(TYPES >> 14),
            "R12": rng.getrandbits(16), "R13": rng.getrandbits(16)}


CALLEES = (("KWP_ServiceTable_Dispatch", 4), ("KWP_Init_ProgrammingSession", 0),
           ("BL_Prog_DeferredResponse_SM", 0))
TESTS = [Case("KWP_Session_Tick", inputs, returns=(), runs=4000,
              watch=CALLEES + (("BL_Kline_SetBaudrate_Wrapper", 3),), stubs=tuple(n for n, _ in CALLEES))]
