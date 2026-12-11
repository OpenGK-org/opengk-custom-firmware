"""asw/ti/ti_maf.c against the assembly it replaced (ti_maf.a66).

The identifier each handler knows, or a random one; the data byte (at
0CE00H) 0, 1, FFh or random; the message length 3, 4 or random; the
tester, standstill and idle bits set in most runs, the other flags, the
temperatures and the counters random (the idle injection offset near its
limits; a fifth of the runs of 0e46bc the offset's request with its
conditions met). lv_ecu_stat bit 14 stays clear (EEPROM writes).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "80afb04"     # last commit with the assembly version

DATA = 0xCE00
IDS = {"KWP_App_Handler_0e4644": (0x95, 0x96),
       "KWP_App_Handler_0e46bc": (0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x1A, 0x1B, 0x1C, 0x20, 0x23, 0x24,
                                  0x31, 0x32, 0x39, 0x3A, 0x3B, 0x3C, 0x70, 0x71, 0x72, 0x73, 0x74, 0x79, 0x7A,
                                  0x8E, 0x8F, 0x90, 0x91, 0xA0),
       "KWP_App_Handler_0e4d00": (0x90, 0x91, 0x40, 0x41, 0x42)}


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, setp, clrp):
    x = rng.getrandbits(16)
    for bit in setp:
        if rng.random() < 0.85:
            x |= 1 << bit
    for bit in clrp:
        if rng.random() < 0.85:
            x &= ~(1 << bit)
    return w(x)


def inputs(fn):
    def gen(rng):
        i = rng.choice(IDS[fn]) if rng.random() < 0.9 else rng.getrandbits(8)
        tco, tmin = rng.getrandbits(8), rng.getrandbits(8)
        v = {"R12": (rng.getrandbits(8) << 8 if rng.random() < 0.3 else 0) | i, "R13": DATA,
             DATA: b(rng.choice((0, 1, 0xFF, 0xFE, 2, rng.getrandbits(8)))),
             ram("kwp_msg_len"): w(rng.choice((4, 4, 3, 3, rng.getrandbits(16)))),
             ram("lv_ecu_stat"): w(int.from_bytes(flags(rng, (9,), ()), "little") & ~0x4000),
             ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11, 14), ()),
             ram("state_out_req"): flags(rng, (), (0,)), ram("lv_conf_mis"): w(rng.getrandbits(16)),
             ram("lv_maf_trim"): w(rng.getrandbits(16)), ram("lv_asr_req"): w(rng.getrandbits(16)),
             ram("lv_diag_trip_avl_ivvt"): w(rng.getrandbits(16)),
             ram("lv_iga_dif_max_er"): w(rng.getrandbits(16)),
             ram("lv_cam_err"): flags(rng, (), (12, 0, 2, 7)),
             ram("lv_dur_igc_0_err"): flags(rng, (), (13, 14, 0, 1, 2, 3)),
             ram("inh_iv_as"): b(rng.choice((0, 1, 2, 4, 8, 9, rng.getrandbits(8)))),
             ram("conf_cp"): b(rng.choice((0, 1, rng.getrandbits(8)))),
             ram("vs"): b(rng.choice((0, 0, rng.getrandbits(8)))),
             ram("tco"): b(rng.choice((tco, tmin, tmin + 1))),
             ram("ti_co_is"): w(rng.choice((0, -0x200, -0x1FE, -0x1FC, 0x1FC, 0x1FA, 0x1F8, -0x8000, 0x7FFF,
                                            rng.getrandbits(16)))),
             ram("n_sp_is_adj_asa"): b(rng.choice((0, 0xFF, rng.getrandbits(8)))),
             ram("imob_inj_cut"): b(rng.getrandbits(8)),
             "cal": {cal("c_tco_min_co_is"): b(tmin), cal("c_tco_min_n_asa"): b(tmin),
                     cal("c_conf_vs"): b(rng.choice((0, 1, 2)))}}
        if fn == "KWP_App_Handler_0e46bc" and rng.random() < 0.2:
            # the idle injection offset, its conditions met
            v.update({"R12": 0x90, ram("kwp_msg_len"): w(4), ram("lv_ecu_stat"): w(0x200),
                      ram("lv_cdn_diag_maf_dif_ch_int"): w(0x4000), ram("lv_conf_mis"): w(0),
                      ram("vs"): b(0), ram("tco"): b(0xFF), ram("lv_cam_err"): w(0), ram("lv_dur_igc_0_err"): w(0),
                      ram("ti_co_is"): w(rng.choice((-0x200, -0x1FD, -0x1FC, -0x1FB, 0x1F8, 0x1F9, 0x1FA,
                                                     0x1FC, rng.getrandbits(16))))})
            v["cal"][cal("c_tco_min_co_is")] = b(0)
        return v
    return gen


TESTS = [Case(fn, inputs(fn), returns=("RL4",), runs=r) for fn, r in
         (("KWP_App_Handler_0e4644", 2000), ("KWP_App_Handler_0e46bc", 8000), ("KWP_App_Handler_0e4d00", 3000))]
