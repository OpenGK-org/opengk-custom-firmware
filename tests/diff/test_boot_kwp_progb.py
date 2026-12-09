"""bsw/boot_kwp_progb.c against the assembly it replaced (bootloader.a66).

20H (programming session B): kwp_comms_flags bit 13 (the change pending)
and the others random, bl_flash_driver_ready 1 or random, bit 5 of
bl_mode_status_flags random (page 0's pointers lead to the same routines);
the K-line channel table page 0's own (0344H), so the baud rate's
callees (BL_Sub_8C778, BL_Kline_SetBaudrate_Wrapper) run, watched with
their three arguments. 0FAH: page 0's reference header (3FE8H, patched
random in both images) copied to 0C00CH or one byte off, "MT", "M" and another byte, or random, a
range of 0-64 bytes at 0C100H (linear 0C004H/0C008H) or an empty one, the
expected CRC (0C000H) the range's or not; the loader's entry at 0C014H
sets bit 14 of 0FD0AH and returns (a mark the call leaves in RAM), the application's hook (0A047AH, FUELPUMP_OUT_INIT by its label)
stubbed and watched.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "afeec0c"       # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def crc16(data, c):
    for b in data:
        c ^= b
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


def stop(rng):
    return {0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)), 0xFD0A: w(rng.getrandbits(16)),
            0xE784: bytes([rng.choice((1, 0, rng.getrandbits(8)))]),
            0xE53C: w(0x0344), 0xE53E: w(0),
            0xE65C: bytes(rng.getrandbits(8) for _ in range(4)),
            0xE661: bytes([rng.getrandbits(8)]),
            0xE772: bytes(rng.getrandbits(8) for _ in range(4)),
            "R15": rng.getrandbits(16)}


def mtos(rng):
    ref = bytes(rng.getrandbits(8) for _ in range(6))
    hdr = bytearray(ref)
    if rng.random() < 0.2:
        hdr[rng.randrange(6)] ^= 1 << rng.randrange(8)
    mt = rng.choice((b"MT", b"MT", b"MT", b"MT", b"M" + bytes([rng.getrandbits(8)]), bytes(rng.getrandbits(8) for _ in range(2))))
    n = rng.choice((0, 1, 2, 16, 64))
    data = bytes(rng.getrandbits(8) for _ in range(64))
    start = 0xC100
    end = start + n - 1 if n else start - 1 - rng.randrange(3)
    c = crc16(data[:n], int.from_bytes(mt, "little"))
    exp = c if rng.random() < 0.8 else rng.getrandbits(16)
    return {0xFD0A: w(rng.getrandbits(16)),
            ("linear", 0x3FE8): ref,
            0xC000: w(exp) + w(rng.getrandbits(16)) + start.to_bytes(4, "little") + end.to_bytes(4, "little") + bytes(hdr) + mt + b"\xef\x05\xdb\x00",  # BSET 0FD0AH.14, RETS
            0xC100: data}


TESTS = [Case("KWP_BL_SID_20_StopDiagSession_progB", stop, returns=(), runs=1000,
              watch=(("BL_Sub_8C778", 3), ("BL_Kline_SetBaudrate_Wrapper", 3))),
         Case("BL_Routine_VerifyAndRunMTOS", mtos, returns=("RL4",), runs=1500,
              watch=(("FUELPUMP_OUT_INIT", 0),), stubs=("FUELPUMP_OUT_INIT",))]
