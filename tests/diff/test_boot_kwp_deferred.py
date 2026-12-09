"""BL_Prog_DeferredResponse_SM (bsw/boot_kwp_tick.c) against the assembly it
replaced (bootloader.a66).

The flash driver ready (0E784H: 1 or random), bl_prog_comm_flags,
kwp_comms_flags and bl_mode_status_flags random (bits 4, 5, 8, 13 of the
first, 12 of the second, 5 of the third pick the path), the counter around
the P2 minimum (0E65EH + 1 and + 10), the PCI byte random; the K-line
channel table page 0's own (0344H), so the rate's callees and the
receive's run; the first byte's blocking send returns at once and is
watched.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "2c7fd4a"       # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    thr = rng.choice((0, 0x19, 6, rng.getrandbits(8)))
    timer = rng.choice((thr, thr + 1, thr + 2, thr + 9, thr + 10, thr + 11, rng.getrandbits(16)))
    return {0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)), 0xFD0A: w(rng.getrandbits(16)),
            0xE77F: bytes(rng.getrandbits(8) for _ in range(7)),       # .. 0E785H, then the driver's
            0xE784: bytes([rng.choice((1, 1, 1, 0, rng.getrandbits(8)))]),
            0xE65E: bytes([thr, rng.getrandbits(8)]),
            0xE54A: w(timer), 0xE54C: w(rng.getrandbits(16)),
            0xE552: w(rng.getrandbits(16)),
            0xE76A: bytes([rng.choice((0, 0x40, 0x80, 0xC0, rng.getrandbits(8)))]),
            0xE772: bytes(rng.getrandbits(8) for _ in range(4)),
            0xE77A: w(rng.getrandbits(16)),
            0xE53C: w(0x0344), 0xE53E: w(0),
            "S0RBUF": rng.getrandbits(9)}


TESTS = [Case("BL_Prog_DeferredResponse_SM", inputs, returns=(), runs=3000,
              watch=(("BL_Kline_SendByte_Blocking", 1),), stubs=("BL_Kline_SendByte_Blocking",))]
