"""bsw/boot_kline_sm.c against the assembly it replaced (bootloader.a66).

The K-line protocol state machine, one call per run: the state 0-15 (or
past them), the flag words (kwp_comms_flags, bl_prog_comm_flags,
bl_mode_status_flags: bit 5, the bootloader's own routines or page 0's
pointers to them) random, the timer around its thresholds (0x15, 7, the P3
timeout, thr_a/thr_b), the K-line's rate around 50000 and the fast
receive's 107000, the byte read (S0RBUF) the one sent last or not, the
lengths around 0 and 1, the request pointers inside the buffer (0E559H-
0E656H) or at its end. The channel's status and the rates' computation run;
the calls with effects elsewhere (the byte's sending, the re-arm, the
timing, security, the CAN mailboxes, the services' dispatch, the receive's
interrupts, the rate's setting) return at once and are watched with their
arguments; the channel table (0E53CH) has ASC0 (mostly). The application's
hook (0A041CH) is a RAM stub that counts its calls. State 6 runs the assembly's receive in both (the shim in the new
image), custom/kwp_program_rx.a66's fast path included.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "fb00f66"     # last commit with the assembly version

HOOK, HOOK_N = 0xC5A0, 0xC5C0


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def counter(at):
    a = at.to_bytes(2, "little")
    return b"\xf2\xf4" + a + b"\x06\xf4\x01\x00" + b"\xf6\xf4" + a + b"\xdb\x00"


def inputs(rng):
    state = rng.choice(list(range(16)) * 3 + [6, 6, 6, 1, 1, 16, rng.getrandbits(8)])
    b = rng.choice((0xE0, 0x00, 0x80, 0xC1, 0x3F, 0x01, rng.getrandbits(8)))
    subst = rng.choice((b, b, rng.getrandbits(8)))
    t = rng.choice((0, 1, 6, 7, 8, 0x0A, 0x0B, 0x14, 0x15, 0x16, 0x21, 0x22, 0x30, 0x36, 0x37, 0x38,
                    5000, 5001, 5002, 0xFFFF,
                    rng.getrandbits(16)))
    reload = rng.choice((49999, 50000, 10400, 106999, 107000, 0x10000, 300000, rng.getrandbits(32)))
    req = rng.choice((0xE559, 0xE559 + rng.randrange(0xF0), 0xE656, 0xE657, 0xE600))
    base = rng.choice((0xE559, req, 0xE559 + rng.randrange(0xF0), 0xE657))
    phase = rng.choice((0, 1, 2, 3, 0xFF, rng.getrandbits(8)))
    return {
        "S0RBUF": b,
        "S0CON": rng.choice((0x8011, 0x8011, rng.getrandbits(16))),     # its error bits: the status's 4-6
        0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)), 0xFD0A: w(rng.getrandbits(16)),
        0xE546: w(rng.choice((0xFF, 0, 2, rng.getrandbits(16)))),          # the buffer's limit
        0xE548: w(rng.getrandbits(16)),
        0xE54A: w(t),
        0xE54C: w(rng.choice((5000, 0, 0xFFFF, 0x10, rng.getrandbits(16)))),   # P3
        0xE550: w(req) + w(base),
        0xE558: bytes([rng.choice((0x36, 0x36, 0x34, rng.getrandbits(8)))]),
        0xE559: bytes(rng.getrandbits(8) for _ in range(0x100)),
        0xE65C: bytes(rng.getrandbits(8) for _ in range(2)),
        0xE65E: bytes([rng.choice((0x19, 0, 0x30, rng.getrandbits(8))), rng.choice((0x37, 0, 1, rng.getrandbits(8)))]),
        0xE660: bytes([rng.choice((0, 0, 1, 4, rng.getrandbits(8)))]),
        0xE662: bytes([rng.getrandbits(8)]),
        0xE765: bytes(rng.getrandbits(8) for _ in range(9)),
        0xE76E: w(rng.getrandbits(16)) + w(rng.getrandbits(16)),
        0xE772: w(reload) + w(reload >> 16),
        0xE77C: w(rng.getrandbits(16)) + bytes([rng.getrandbits(8), rng.getrandbits(8)]),
        0xE780: bytes([phase, rng.choice((0, 1, 2, 0x10, rng.getrandbits(8))), state, subst,
                       rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)]),
        0xA041C: w(HOOK) + w(0), HOOK: counter(HOOK_N), HOOK_N: bytes(2),
        # the K-line's channel table (as in test_boot_kline_io): one channel,
        # ASC0 (with none the receive reads 0)
        0xE53C: w(0xC300 & 0x3FFF) + w(3), 0xC300: bytes([rng.choice((1, 1, 1, 0))]),
    }


EFFECTS = (("BL_Kline_SendByte_Blocking", 1), ("BL_Kline_Comm_Rearm",), ("KWP_Set_TimingCounter_22",),
           ("KWP_SecAccess_GrantFromFlashFlags",), ("CommObj_SetPendingByHandle", 1),
           ("KWP_ServiceTable_Dispatch", 4), ("BL_Kline_SetRxErrIrqEnables", 2),
           ("BL_Kline_SetBaudrate_Wrapper", 3))

TESTS = [Case("BL_Kline_KwpProtocol_SM", inputs, returns=(), runs=6000, max_instructions=2_000_000,
              watch=EFFECTS, stubs=tuple(e[0] for e in EFFECTS))]
