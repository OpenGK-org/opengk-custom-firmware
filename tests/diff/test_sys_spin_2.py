"""asw/sys/sys_spin_2.c against sys_spin_2.a66.

Each function (far): the ports, their direction and open-drain registers,
the SSC's control and interrupt registers and XP2IC random before
(interrupts are off: requests stay pending) and compared after; the port
images (lv_im_acin, lv_im_p6_p4, lv_im_p8_p7), out_latch, state_out_diag and
the flags random; the coding byte at 0A25EAH random. T1 runs (the two
functions wait on it). The external output latch at 0A000H (CS3) can't
be compared: the simulator doesn't read back what was written there, nor
keep ODP4 (0F1CAH), so those writes are checked by reading the code only; R13-R15 preserved for Init_ECU_Ports and Stop_SSC_Outputs
(Stop_All_Outputs's caller passes them to the bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3c0d5c4"

SFRS = ("P2", "DP2", "ODP2", "P3", "DP3", "ODP3", "P4", "DP4", "P6", "DP6", "ODP6", "P7", "ODP7", "P8", "DP8",
        "ODP8", "SSCCON", "SSCRIC", "SSCTIC", "SSCEIC", "XP2IC")
BL = ("R13", "R14", "R15")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {n: rng.getrandbits(16) for n in SFRS}
    v["SSCCON"] &= 0x7FFF                                        # the SSC off
    for n in ("lv_im_acin", "lv_im_p6_p4", "lv_im_p8_p7", "out_latch", "state_out_diag", "sched_flags2",
              "ssc_req", "xp2_req_mask", "xp2_req_mask_inv"):
        v[ram(n)] = w(rng.getrandbits(16))
    v[ram("msk_cyl_tipr")] = bytes([rng.getrandbits(8)])
    v[0xA25EA] = bytes([rng.getrandbits(8)])
    v.update({"R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)})
    return v


TESTS = [Case("Init_Msk_Cyl_Tipr", inputs, returns=SFRS, runs=200),
         Case("Debounce_Port_Inputs", inputs, returns=SFRS, runs=1000),
         Case("Init_ECU_Ports", inputs, returns=SFRS, preserves=BL, runs=300),
         Case("Init_SSC_Ints", inputs, returns=SFRS, runs=200),
         Case("Stop_SSC_Outputs", inputs, returns=SFRS, preserves=BL, runs=300)]
