"""asw/comm/comm_lid.c against the assembly it replaced (bitasm.a66).

SID 21h's local identifiers: each supported one (and random ones), LID
90h's index 0-6; the status bits random, the values scaled from random
RAM. KWP_IO_Return_Control and the I/O control: each local identifier they
know (and random ones), the request length 3, 4 or random, the session
bit (lv_ecu_stat bit 9) set in most runs, the configuration bits random, the
values on their limits (ti_co_is, the coolant temperature on its minimum,
kwp_dtc_mem_sel 0, 1 or random); the reply buffer at 0E100H, its first byte 1 in
most runs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "650ff6d"     # last commit with the assembly version

BUF = 0xE100

LIDS21 = (0x01, 0x02, 0x03, 0x04, 0x05, 0x08, 0x80, 0x90, 0x91, 0x92, 0xF1)
LIDS_AS = (0x3F, 0x60, 0x70, 0x80, 0x8E, 0x8F, 0x90, 0x91, 0xA0)
LIDS_IO = (0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x1A, 0x1B, 0x1C, 0x20, 0x23, 0x24, 0x31, 0x32,
           0x39, 0x3A, 0x3B, 0x3C, 0x71, 0x72, 0x73, 0x74, 0x79, 0x7A, 0x40, 0x41, 0x42, 0x8E, 0x8F,
           0x90, 0x91, 0x95, 0x96, 0xA0)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def common(rng, lids):
    lid = rng.choice(lids) if rng.random() < 0.9 else rng.getrandbits(8)
    tmin = rng.getrandbits(8)
    v = {"R12": lid, "R13": BUF,      # every caller zero-extends the byte (MOVBZ)
         # the first byte 1 (the 95h/96h requests' option) or random
         BUF: bytes([1 if lid in (0x95, 0x96) and rng.random() < 0.8 else rng.getrandbits(8)])
         + bytes(rng.getrandbits(8) for _ in range(9)),
         ram("kwp_msg_len"): w(rng.choice((3, 3, 4, 4, rng.getrandbits(16)))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) | (0x200 if rng.random() < 0.8 else 0)),
         ram("kwp_lid90_idx"): b(rng.randint(0, 6)),
         ram("kwp_dtc_mem_sel"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("conf_cp"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("conf_diagcp"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("conf_lam"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("conf_vs"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("syn_eng"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("run_eng"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("hld_adj_ivvt_in_1"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("inh_iv_as"): b(rng.choice((0, 1, 2, 4, 8, rng.getrandbits(8)))),
         ram("tco"): b(rng.choice((tmin, tmin + 1, rng.getrandbits(8)))),
         ram("ti_co_is"): w(rng.choice((-0x201, -0x200, -0x1FF, 0x1FB, 0x1FC, 0x1FD, 0, rng.getrandbits(16)))),
         ram("lam_bank_1_ls_up_vls_up_high"): b(rng.getrandbits(8)),
         # the idle speed below the scaled byte's saturation (n / 10 < 100h)
         ram("n_sp_is"): w(rng.choice((rng.randint(0, 0xA00), rng.getrandbits(16)))),
         "cal": {cal("c_tco_min_n_asa"): b(tmin)}}
    for n in ("flags_fd8e", "lv_maf_trim", "state_out_req", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


def sid21(rng):
    return common(rng, LIDS21)


def inh(rng):
    return common(rng, LIDS_AS)


def io(rng):
    return common(rng, LIDS_IO)


TESTS = [Case("KWP_SID21_ResolveLID_Descriptor", sid21, returns=(), runs=4000),
         Case("KWP_IO_Return_Control", inh, returns=("RL4",), runs=2000),
         Case("KWP_IO_Report_State", io, returns=("R4",), runs=6000)]
