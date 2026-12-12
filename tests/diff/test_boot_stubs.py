"""bsw/boot_stubs.c against the assembly it replaced (bootloader.a66).

The settings on random RAM. The dispatch stubs and wrappers with R12-R15
random: their callee's calls are watched, so R12-R15 at the callee's entry
(those the stub sets and those it passes on untouched) are compared; the
session entries return at once (on random RAM they would hang), the
K-line wrappers' callees run (but the baud selection, which hangs on random
RAM) and the wrappers' R4:R5 are compared after (not the baud setting's:
BL_Kline_SetBaudrate returns nothing since its C, and no caller reads them).
The mailbox set-up: the CAN register space and DP4 (only bits 5 and 6
varied, the boot has 60H: port 4's other pins carry address lines, a random
direction breaks the bus). The session time-out:
kwp_comms_flags bit 8, the counter and the limit around each other.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "0da044d"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def regs(rng):
    return {"R12": rng.getrandbits(16), "R13": rng.getrandbits(16), "R14": rng.getrandbits(16),
            "R15": rng.getrandbits(16)}


def timeout(rng):
    v = regs(rng)
    lim = rng.choice((0x1388, 0xEA60, 0xFFEE, rng.getrandbits(16)))
    v.update({0xFD00: w(rng.getrandbits(16)), 0xE54C: w(lim),
              0xE54A: w((lim + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.7 else rng.getrandbits(16))})
    return v


def stub(name, callee, runs=200, inputs=regs, returns=(), run=False):
    """the callee watched (R12-R15 at its entry compared); it returns at once
    unless run"""
    return Case(name, inputs, returns=returns, watch=(callee,), runs=runs, stubs=() if run else (callee,))


TESTS = [Case("BL_Set_fd00_bit10", returns=(), runs=50),
         Case("BL_Set_e661_17", returns=(), runs=50),
         Case("KWP_Set_TimingCounter_22", returns=(), runs=50),
         Case("BL_Flash_ClearDriverReady", returns=(), runs=50),
         Case("KWP_BL_SID_3E_TesterPresent_progB", returns=(), runs=50),
         stub("KWP_Disp_EnterStd_Ch1", "KWP_ENTER_STANDARDSESSION"),
         stub("KWP_Disp_ResetRx_Ch0", "KWP_COMM_RESETRXCHANNELS"),
         stub("KWP_Disp_ResetRx_Ch1", "KWP_COMM_RESETRXCHANNELS"),
         stub("KWP_Disp_ResetRx_Ch2", "KWP_COMM_RESETRXCHANNELS"),
         stub("KWP_Disp_RespFlush_Ch0", "KWP_RESPONSE_FLUSH"),
         stub("KWP_Disp_EnterProg_Ch1", "KWP_ENTER_PROGRAMMINGSESSION"),
         Case("BL_CAN_Init_Mailboxes", lambda rng: {"DP4": rng.choice((0x00, 0x20, 0x40, 0x60))}, returns=("DP4",), memory=[(0xEE00, 0xF000)], runs=30),
         Case("KWP_CheckSessionTimeout", timeout, returns=(), watch=("KWP_INIT_PROGRAMMINGSESSION",),
              stubs=("KWP_INIT_PROGRAMMINGSESSION",), runs=500),
         stub("q_BL_Kline_GetChannelStatus", "BL_KLINE_GETCHANNELSTATUS", returns=("R4", "R5"), run=True),
         stub("q_BL_Kline_BaudSelect_w", "Q_BL_KLINE_BAUDSELECT"),
         stub("BL_Kline_SetBaudrate_Wrapper", "BL_KLINE_SETBAUDRATE", run=True),
         stub("BL_Kline_GetAchievableBaudrate_Wrapper", "BL_KLINE_GETACHIEVABLEBAUDRATE", returns=("R4", "R5"), run=True)]
