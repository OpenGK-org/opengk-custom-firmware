"""asw/diag/diag_output.c against diag_output.a66.

Each function (far). ssc_req's busy bits (4/12, 5/6/13/14) clear in
most runs, ssc_stg_echo 96H and ssc_rly_echo 0A6H in most (the measurement's
evaluation), sched_flags2 random (bit 5 / bit 12: first pass or not),
the feedback bytes and words random; XP2IC random (interrupts are off: the
request stays pending) and compared after; for Diag_Output_SecAir and
Reset_Relay_Diag R13-R15 too (Stop_All_Outputs calls them, and its caller
passes R13-R15 on into the bootloader).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5333de7"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    c12 = rng.getrandbits(16)
    if rng.random() < 0.7:
        c12 &= ~0x7070
    v = {ram("ssc_req"): w(c12), ram("sched_flags2"): w(rng.getrandbits(16)),
         ram("ssc_stg_echo"): b(rng.choice((0x96, 0x96, 0x96, 0x69, rng.getrandbits(8)))),
         ram("ssc_rly_echo"): b(rng.choice((0xA6, 0xA6, 0xA6, 0x59, rng.getrandbits(8)))),
         "XP2IC": rng.getrandbits(16),
         "R13": rng.getrandbits(16), "R14": rng.getrandbits(16), "R15": rng.getrandbits(16)}
    for n in ("ssc_rly_fb", "ssc_stg_fb_0", "ssc_stg_fb_1", "ssc_stg_fb_2"):
        v[ram(n)] = b(rng.getrandbits(8))
    for n in ("stg_diag_msk", "stg_diag_msk_z1", "stg_diag_msk_z2", "dtc_cond_s1", "dtc_cond_s2", "dtc_cond_s3", "dtc_cond_s_any",
              "dtc_rly_cond1", "dtc_rly_cond2", "ssc_out_word_prev", "dtc_rly_cond_any", "ssc_out_word", "state_out_diag"):
        v[ram(n)] = w(rng.choice((0, 0xFFFF, rng.getrandbits(16))))
    return v


BL = ("R13", "R14", "R15")
TESTS = [Case(f, inputs, returns=("XP2IC",), preserves=p, runs=r) for f, p, r in
         (("Diag_Output_EGR", (), 2000), ("Reset_Output_Stage_Diag", (), 200), ("Diag_Output_SecAir", BL, 2000),
          ("Reset_Relay_Diag", BL, 200))]
