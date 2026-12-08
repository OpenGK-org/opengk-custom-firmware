"""bsw/boot_kline_io.c against the assembly it replaced (bootloader.a66).

The channel table (0E53EH:0E53CH, page:offset) in RAM at 0C300H or in page
0 at 3F90H, its count 0-3 or random, the offset's page bits either way; the channel 0-3 or
random; the byte to send and the receive buffer random; the interrupt
control registers and the enables' shadow (0E540H) random. Compared: the
ASC0 registers by name (S0CON, S0BG, the four control registers; S0TBUF as
the simulator reads it back), RAM (bl_mode_status_flags, the shadow, the
wrappers' buffer).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "47f5649"     # last commit with the assembly version

TBL, TBL0 = 0xC300, 0x3F90      # in RAM; in page 0 (a byte of boot_info's ID string, patched)
ICS = ("S0TIC", "S0RIC", "S0EIC", "S0TBIC")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def base(rng):
    count = bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))])
    if rng.random() < 0.5:          # in RAM, page 3
        tbl, page = TBL, 3
    else:                           # in page 0, as the bootloader's own tables are
        tbl, page = TBL0, 0
    v = {0xE53C: w((tbl & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), 0xE53E: w(page),
         ("linear", tbl): count,
         0xE540: bytes([rng.getrandbits(8)]),
         "R12": rng.choice((0, 1, 2, 3, rng.getrandbits(16))),
         "R13": rng.getrandbits(16)}
    for ic in ICS:
        v[ic] = rng.getrandbits(8)
    return v


def init(rng):
    v = base(rng)
    v["S0CON"] = rng.getrandbits(16)
    v["S0BG"] = rng.getrandbits(13)
    return v


def rx(rng):
    v = base(rng)
    v["S0RBUF"] = rng.getrandbits(9)
    return v


def tobuf(rng):
    v = rx(rng)
    v["R13"] = 0xC310
    return v


def frombuf(rng):
    v = base(rng)
    v[0xC310] = w(rng.getrandbits(16))
    v["R13"] = 0xC310
    return v


TESTS = [Case("BL_Kline_ASC0_Init", init, returns=("S0CON", "S0BG") + ICS, runs=200),
         Case("BL_Kline_TX_Byte", base, returns=("S0TBUF",) + ICS, runs=1000),
         Case("BL_Kline_RX_Byte", rx, returns=("R4",), runs=1000),
         Case("BL_Kline_WriteSerialIrqEnables", base, returns=ICS, runs=1000),
         Case("BL_Kline_SetRxIrqEnable", base, returns=ICS, runs=1000),
         Case("BL_Kline_SetErrIrqEnable", base, returns=ICS, runs=1000),
         Case("BL_Kline_RxByte_ToBuf", tobuf, returns=(), runs=500),
         Case("BL_Kline_TxByte_FromBuf", frombuf, returns=("S0TBUF",), runs=500)]
