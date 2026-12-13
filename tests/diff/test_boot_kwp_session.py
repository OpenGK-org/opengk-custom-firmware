"""bsw/boot_kwp_session.c against the assembly it replaced (bootloader.a66).

The flag words random (kwp_comms_flags bit 13 either way), R12-R15 random.
StopCommunication: KWP_Init_ProgrammingSession returns at once and is
watched (R12-R15 at its entry). The buffers' reset: the pending-flag clears
return at once and are watched in order. The reset by session: the session
state 0, 2, 4, 6 or random, the two resets watched. The baud rate: the
channel table as in test_boot_kline_io (count 0-3 or random), the rate
around 10400-750000 baud, S0BG compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "8179d9b"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def base(rng):
    return {0xFD00: w(rng.getrandbits(16)), 0xFD04: w(rng.getrandbits(16)),
            0xE660: bytes([rng.choice((0, 2, 4, 6, rng.getrandbits(8)))]),
            "R12": rng.getrandbits(16), "R13": rng.getrandbits(16), "R14": rng.getrandbits(16),
            "R15": rng.getrandbits(16)}


def baud(rng):
    v = base(rng)
    rate = rng.choice((10400, 19200, 57600, 125000, 300000, 750000, rng.randrange(1000, 1000000)))
    v.update({0xE53C: w(0xC300 & 0x3FFF), 0xE53E: w(3), 0xC300: bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
              "R12": rng.choice((0, 1, 2, 3, rng.getrandbits(16))), "R13": rate & 0xFFFF, "R14": rate >> 16})
    return v


TESTS = [Case("KWP_BL_SID_82_StopCommunication", base, returns=(), watch=("KWP_INIT_PROGRAMMINGSESSION",),
              stubs=("KWP_INIT_PROGRAMMINGSESSION",), runs=500),
         Case("KWP_BL_SID_20_StopDiagnosticSession", base, returns=(), runs=500),
         Case("KWP_Rx_Buffers_Reset", base, returns=(), watch=("COMMOBJ_CLEARPENDINGFLAGBYHANDLE",),
              stubs=("COMMOBJ_CLEARPENDINGFLAGBYHANDLE",), runs=200),
         Case("?KWP_RxBuf_Reset_BySession", base, returns=(),
              watch=("KWP_RXBUF_RESET_CLRFD04", "KWP_RXBUF_RESET_CLRFD02"), runs=500),
         Case("BL_Kline_SetBaudrate", baud, returns=("S0BG",), runs=1000)]
