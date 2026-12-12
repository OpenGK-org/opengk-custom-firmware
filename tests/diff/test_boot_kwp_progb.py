"""bsw/boot_kwp_progb.c against the assembly it replaced (bootloader.a66).

20H (programming session B): kwp_comms_flags bit 13 (the change pending)
and the others random, bl_flash_driver_ready 1 or random, bit 5 of
bl_mode_status_flags random (page 0's pointers lead to the same routines);
the K-line channel table page 0's own (0344H), so the baud rate's
callees (BL_Kline_GetAchievableBaudrate_Wrapper, BL_Kline_SetBaudrate_Wrapper) run, watched with
their three arguments. 0FAH: page 0's reference header (3FE8H, patched
random in both images) copied to 0C00CH or one byte off, "MT", "M" and another byte, or random, a
range of 0-64 bytes at 0C100H (linear 0C004H/0C008H) or an empty one, the
expected CRC (0C000H) the range's or not; the loader's entry at 0C014H
sets bit 14 of 0FD0AH and returns (a mark the call leaves in RAM), the application's hook (0A047AH, STOP_ALL_OUTPUTS by its label)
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


def start(rng):
    """10H (table B): the session list (610H: count, 614H: page:offset)
    patched to 4 types in RAM at 0C580H, the request's type one of them or
    not, the message 2, 3 (selector 1-5 or not), 6 (selector 6 and a
    24-bit rate near a standard one, past 0FB770H, or random) or random"""
    v = stop(rng)
    types = bytes(rng.choice((0x81, 0x82, 0x85, 0x86, rng.getrandbits(8))) for _ in range(4))
    n = rng.choice((2, 3, 6, 2, 3, 6, rng.getrandbits(16)))
    sel = rng.choice((1, 2, 3, 4, 5, 6, 0, rng.getrandbits(8)))
    rate = rng.choice((10400, 9600, 19200, 125000, 300000, 300001, 0x0FB770, 0x0FB771, rng.getrandbits(24),
                       rng.randrange(20000, 65536), rng.randrange(300, 4000), rng.randrange(300, 4000)))
    # (the deviation, (diff x 1000) mod 10000H over the rate, passes 2% only below about 3100)
    if rng.random() < 0.3:
        rate = rate * rng.choice((99, 101, 97, 103)) // 100
    req = bytes([rng.choice(list(types) + [rng.getrandbits(8)]), 6 if n == 6 and rng.random() < 0.8 else sel])
    req += (rate & 0xFFFFFF).to_bytes(3, "big") + bytes(rng.getrandbits(8) for _ in range(4))
    v.update({0xE548: w(n), 0xE550: w(0xC600), 0xE552: w(0xC700), 0xC600: req,
              0xC700: bytes(rng.getrandbits(8) for _ in range(16)),
              0xC580: types, ("linear", 0x610): bytes([rng.choice((4, 4, 1, 0))]),
              ("linear", 0x614): w(0xC580 & 0x3FFF) + w(0xC580 >> 14),
              0xE776: bytes(rng.getrandbits(8) for _ in range(4)),
              0xE54C: w(rng.getrandbits(16)),
              0xE784: bytes([rng.choice((1, 1, 0, rng.getrandbits(8)))])})
    return v


TESTS = [Case("KWP_BL_SID_10_StartDiagSession_progB", start, returns=(), runs=3000,
              watch=(("BL_Kline_GetAchievableBaudrate_Wrapper", 3), ("BL_Kline_SetBaudrate_Wrapper", 3), ("BL_EnterProgrammingSession", 0)),
              stubs=("BL_EnterProgrammingSession",)),
         Case("KWP_BL_SID_20_StopDiagSession_progB", stop, returns=(), runs=1000,
              watch=(("BL_Kline_GetAchievableBaudrate_Wrapper", 3), ("BL_Kline_SetBaudrate_Wrapper", 3))),
         Case("BL_Routine_VerifyAndRunMTOS", mtos, returns=("RL4",), runs=1500,
              watch=(("STOP_ALL_OUTPUTS", 0),), stubs=("STOP_ALL_OUTPUTS",))]
