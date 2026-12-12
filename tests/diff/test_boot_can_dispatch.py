"""bsw/boot_can_dispatch.c against the assembly it replaced (bootloader.a66).

bl_mode_status_flags random (bit 5: the bootloader's own routine or the
application's through its table at 0A047EH-0A0489H, an indirect far call),
R12-R15 random but for the pointers (the result bytes and the data words in
RAM at 0C400H on); both callees of each entry return at once and are
watched, so the path taken and R12-R15 at the callee's entry are compared,
and the receive's data words and length (0C195H, 0C19AH) random. The K-line
enables: the channel table as in test_boot_kline_io, the enables' callees
running. The re-arm: its two callees (page 0's pointer at 252H is
BL_Kline_SetRxErrIrqEnables) return at once and are watched.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "01f5ceb"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def regs(rng):
    return {"R12": rng.getrandbits(16), "R13": rng.getrandbits(16), "R14": rng.getrandbits(16),
            "R15": rng.getrandbits(16), 0xFD0A: w(rng.getrandbits(16)), 0xFD00: w(rng.getrandbits(16)),
            0xFD02: w(rng.getrandbits(16)),
            0xC194: bytes(rng.getrandbits(8) for _ in range(2)),
            0xC19A: bytes(rng.getrandbits(8) for _ in range(4))}


def poll(rng):
    v = regs(rng)
    v["R13"] = 0xC400
    return v


def rx(rng):
    v = regs(rng)
    v.update({"R14": 0xC410, "R15": 0xC420})
    return v


def enables(rng):
    v = regs(rng)
    v.update({0xE53C: w(0xC300 & 0x3FFF), 0xE53E: w(3), 0xC300: bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))]),
              "R12": rng.choice((0, 1, rng.getrandbits(16))),
              "R13": rng.getrandbits(8) << 8 | rng.choice((0, 0, 1, rng.getrandbits(8)))})
    for ic in ("S0TIC", "S0RIC", "S0EIC"):
        v[ic] = rng.getrandbits(8)
    return v


def pair(boot, app):
    return dict(watch=(boot, app), stubs=(boot, app))


TESTS = [Case("BL_CAN2_Poll_Dispatch", poll, returns=(), runs=500, **pair("BL_CAN2_POLL_STATUS", "App_CAN2_Poll_Status")),
         Case("BL_CAN2_Tx_Dispatch", regs, returns=(), runs=500, **pair("BL_CAN2_TX_SETUPMSGOBJ", "App_CAN2_Tx_SetupMsgObj")),
         Case("BL_CAN2_Rx_Dispatch", rx, returns=(), runs=500, **pair("BL_CAN2_RX_READMSGOBJ", "App_CAN2_Rx_ReadMsgObj")),
         Case("BL_Kline_SetRxErrIrqEnables", enables, returns=("S0TIC", "S0RIC", "S0EIC"), runs=1000),
         Case("BL_Kline_Comm_Rearm", regs, returns=(), runs=500,
              watch=("BL_KLINE_SETRXERRIRQENABLES",), stubs=("BL_KLINE_SETRXERRIRQENABLES",))]
