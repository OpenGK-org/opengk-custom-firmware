"""bsw/boot_kline_drv.c against the assembly it replaced (bootloader.a66).

The channel table (0E53EH:0E53CH, page:offset): the bootloader's own in page
0 (0344H, its record at 0330H) or one in RAM at 0C300H, its count 0-2 or
random, the offset's page bits random; the RAM table's record at 0C320H:
the mode 0-9 or random, the parity byte, S0CON's base value and the baud
rate random, each callback none or a stub in RAM (0C5A0H) that stores
R12-R15 at 0C5C0H (compared) and returns. bl_mode_status_flags random (bit 5: the
bootloader's routines or page 0's pointers; Service_Dispatch's pointer at
236H patched to the RAM stub, as the others lead where the bootloader's
path does), but where the call would wait for the transmitter forever (the
shut-down's wait is not covered). BaudSelect's channel table (0E53CH) random
before the call. Baud rates for the reload: 0, around the
base rates, the K-line's, random. Compared: the ASC0 registers by name,
P3/DP3/ODP3, R4:R5 where there is a result, RAM. InitBaud_Default's second
callee is watched without its registers: the assembly left its first
callee's R15 there (the reload's leftover), the C the caller's; the
wrapper and BL_Kline_SetBaudrate (C) don't read it, and what they get in
R13/R14 shows in S0BG and 0E772H/0E774H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "068ab0f"     # last commit with the assembly version

# the callback: a stub in RAM (the same in both images; an application
# routine's address can differ, the references being built by an older
# compiler) that stores R12-R15 at 0C5C0H and returns
CB_ADDR, CB_REGS = 0xC5A0, 0xC5C0
CB_CODE = b"".join(bytes([0xF6, 0xFC + k]) + (CB_REGS + 2 * k).to_bytes(2, "little") for k in range(4)) + b"\xdb\x00"

TBL, REC = 0xC300, 0xC320
ICS = ("S0TIC", "S0RIC", "S0EIC", "S0TBIC")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def baud(rng):
    return rng.choice((0, 1, 240, 9600, 10400, 19200, 57600, 500000, 499999, 500001, 750000,
                       749999, 750001, 1000000, rng.getrandbits(16), rng.getrandbits(20),
                       rng.getrandbits(32)))


def cb(rng):
    return (0, 0) if rng.random() < 0.3 else (CB_ADDR & 0xFFFF, CB_ADDR >> 16)


def table(rng, own=True):
    """the channel table: page 0's own, or one in RAM with a random record"""
    v = {0xFD0A: w(rng.getrandbits(16)), CB_ADDR: CB_CODE, CB_REGS: bytes(8),
         "S0CON": rng.getrandbits(16)}
    if own and rng.random() < 0.3:
        off, page = 0x0344, 0
    else:
        off, page = TBL, 3
        rec = REC | rng.choice((0, 0x4000, 0xC000))
        b = baud(rng)
        body = bytes([rng.getrandbits(8), rng.choice(list(range(10)) + [rng.getrandbits(8)]),
                      rng.choice((0, 1, 2, 3, rng.getrandbits(8))), rng.getrandbits(8)])
        body += w(rng.getrandbits(16)) + w(b)
        for _ in range(3):
            o, s = cb(rng)
            body += w(o) + w(s)
        v[TBL] = bytes([rng.choice((0, 1, 2, rng.getrandbits(8))), rng.getrandbits(8)]) + w(rec) + w(3)
        v[REC] = body
    v.update({0xE53C: w((off & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), 0xE53E: w(page)})
    for k in ("R12", "R13", "R14", "R15"):
        v[k] = rng.getrandbits(16)
    return v, off, page


def flags(rng):
    return {0xFD0A: w(rng.getrandbits(16))}


def hook(rng):
    return table(rng, own=False)[0]


def select(rng):
    v, off, page = table(rng)
    v.update({"R12": off | rng.choice((0, 0x4000, 0xC000)), "R13": page,
              0xE53C: w(rng.getrandbits(16)), 0xE53E: w(rng.getrandbits(16))})    # set by the call
    for ic in ICS:
        v[ic] = rng.getrandbits(16)
    for r in ("P3", "DP3", "ODP3"):
        v[r] = rng.getrandbits(16)
    return v


def achievable(rng):
    v, _, _ = table(rng)
    b = baud(rng)
    v.update({"R12": rng.choice((0, 1, 2, rng.getrandbits(16))), "R13": b & 0xFFFF, "R14": b >> 16})
    return v


def status(rng):
    v, _, _ = table(rng)
    v["R12"] = rng.choice((0, 1, 2, rng.getrandbits(16)))
    return v


def reload(rng):
    b = baud(rng)
    return {"S0CON": rng.getrandbits(16), "R12": b & 0xFFFF, "R13": b >> 16}


def shutdown(rng):
    v = {0xFD0A: w(rng.getrandbits(16) & ~2 | 1), "S0BG": rng.getrandbits(13), "S0CON": rng.getrandbits(16),
         "S0TBUF": rng.getrandbits(9)}
    for ic in ICS:
        v[ic] = rng.getrandbits(16)
    return v


def regs(rng):
    v = {k: rng.getrandbits(16) for k in ("R12", "R13", "R14", "R15")}
    v[0xFD0A] = w(rng.getrandbits(16))
    return v


def dispatch(rng):
    """page 0's pointer (236H) at the RAM stub: the two paths differ"""
    v = regs(rng)
    v.update({("linear", 0x236): w(CB_ADDR) + w(CB_ADDR >> 16), CB_ADDR: CB_CODE, CB_REGS: bytes(8)})
    return v


def initbaud(rng):
    v, _, _ = table(rng)
    v.update({0xFD02: w(rng.getrandbits(16)), 0xE782: bytes([rng.getrandbits(8)]),
              0xE772: w(rng.getrandbits(16)), 0xE774: w(rng.getrandbits(16))})
    return v


def sendbyte(rng):
    """the transmitter free (status bit 0: flag 0, a channel 0 the table counts)"""
    v, _, _ = table(rng)
    v[0xFD0A] = w(rng.getrandbits(16) | 1)
    if TBL in v:
        v[TBL] = bytes([rng.choice((1, 2, rng.getrandbits(8) | 1))]) + v[TBL][1:]
    return v


def tobuf(rng):
    v, _, _ = table(rng)
    v.update({"R12": rng.choice((0, 1, rng.getrandbits(16))), "R13": 0xC380, "S0RBUF": rng.getrandbits(9)})
    return v


def frombuf(rng):
    v, _, _ = table(rng)
    v["R12"] = rng.choice((0, 1, rng.getrandbits(16)))
    return v


def on(*names):
    return dict(watch=names, stubs=names)


S0 = ("S0CON", "S0BG") + ICS
TESTS = [Case("BL_Kline_OnTxBufIrq", flags, returns=(), runs=100),
         Case("BL_Kline_TxByte_Handler", hook, returns=(), runs=500),
         Case("BL_Kline_OnRxIrq", hook, returns=(), runs=500),
         Case("?BL_Kline_ChannelOp", hook, returns=(), runs=500),
         Case("q_BL_Kline_BaudSelect", select, returns=("R4",) + S0 + ("P3", "DP3", "ODP3"), runs=1000),
         Case("BL_Kline_GetAchievableBaudrate", achievable, returns=("R4", "R5"), runs=1000),
         Case("BL_Kline_GetChannelStatus", status, returns=("R4", "R5"), runs=1000),
         Case("BL_Kline_ASC0_Shutdown", shutdown, returns=S0 + ("S0TBUF",), runs=200),
         Case("BL_Kline_CalcBaudrateReload", reload, returns=("R4",), runs=2000),
         Case("BL_Kline_Service_Dispatch", dispatch, returns=(), runs=500, **on("j_BL_Kline_KwpProtocol_SM")),
         Case("j_BL_Kline_KwpProtocol_SM", regs, returns=(), runs=100, **on("BL_Kline_KwpProtocol_SM")),
         Case("BL_Kline_InitBaud_Default", initbaud, returns=("S0BG", "S0CON"), runs=500,
              watch=("BL_Kline_GetAchievableBaudrate_Wrapper", ("BL_Kline_SetBaudrate_Wrapper",))),
         Case("BL_Kline_SendByte_Blocking", sendbyte, returns=("S0TBUF",), runs=500),
         Case("q_BL_Kline_RxByte_ToBuf", tobuf, returns=(), runs=300),
         Case("q_BL_Kline_TxByte_FromBuf", frombuf, returns=("S0TBUF",), runs=300),
         Case("BL_Stub_Empty_08c7f4", regs, returns=(), runs=20)]
