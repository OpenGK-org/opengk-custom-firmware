"""asw/sys/sys_smartra.c against sys_smartra.a66.

Each function (far): the serial port's control, baud rate and receive
interrupt registers, P3/P8 and their direction and open-drain registers
random before (interrupts are off: requests stay pending) and compared
after. The phase 0-7 or random, the byte timer around each phase's limit
(14H, 1, 4, 25BH), the ignition (lv_ecu_stat bit 9) and the link's flags
random; the bootloader's transmit routine (through Push_To_System_Stack)
runs as it is, its call compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a6f3e62"

SFRS = ("S0RIC", "S0CON", "S0BG", "P3", "DP3", "ODP3", "P8")
# the transmit routine (q_BL_Kline_BaudSelect_w) takes R12 and R13 alone: the C
# passes 0 in R14/R15, the assembly its own leftovers
WATCH = (("Push_To_System_Stack", 2), ("SMARTRA_tx_begin",), ("SMARTRA_flush_RX_buffers",))


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v["S0CON"] &= 0x7FFF                                         # the port off: nothing sent or received
    lim = rng.choice((0x14, 1, 4, 0x25B))
    v[ram("smartra_byte_timer")] = w(rng.choice((lim, lim + 1, lim - 1, 0, rng.getrandbits(16))))
    v[ram("smartra_comms_phase")] = bytes([rng.choice((0, 1, 2, 3, 4, 5, 6, 7, rng.getrandbits(8)))])
    v[ram("smartra_io_subphase")] = bytes([rng.getrandbits(8)])
    for n in ("smartra_comms_status", "lv_err_com_resp_imob", "lv_ecu_stat", "lv_im_p8_p7"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case(f, inputs, returns=SFRS, watch=WATCH, runs=r) for f, r in
         (("SMARTRA_flush_RX_buffers", 300), ("SMARTRA_tx_begin", 300), ("SMARTRA_comms_timeout_monitor", 3000),
          ("SMARTRA_clear_comms_timeout_flags", 200))]
