"""asw/ivvt/ivvt_raw.c against the assembly it replaced (ivvt_raw.a66):
the cam position below, at and past 3C0H, the cam level 0 or not, speeds,
loads, openings and throttle random (the firmware's own maps and curves),
each cam error bit; the overlap with the calibrated cam positions random
(written into both images), negative sometimes."""
import os
import sys

from difftest import Case

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _syms import ram, cal  # noqa: E402

REF = "b2d4414"     # last commit with the assembly version


def b(rng):
    return bytes([rng.getrandbits(8)])


def flags(rng, bits, p=0.2):
    w = rng.getrandbits(16)
    for x in bits:
        w &= ~(1 << x)
        if rng.random() < p:
            w |= 1 << x
    return w


def inputs(rng):
    return {
        ram("n_32"): b(rng), ram("cam_1_level"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
        ram("cam_edge_t_lo"): rng.getrandbits(16), ram("cam_edge_t_hi"): rng.getrandbits(16),
        ram("cam_1_psn_av"): rng.choice((0x3BF, 0x3C0, 0x3C1, rng.getrandbits(11), rng.getrandbits(16))),
        ram("lv_cam_err"): flags(rng, (0, 1, 6)), ram("opg_av_isa"): rng.getrandbits(16), ram("tps"): b(rng),
        ram("lv_cyl_f393"): b(rng), ram("maf_ivvt"): rng.getrandbits(16),
        ram("ivvt_in_1_struct_pos_ivvt_cam"): b(rng),
        "cal": {cal("c_cam_ref_cor_ivvt_in_1"): rng.getrandbits(16).to_bytes(2, "little"),
                cal("c_crlc_maf_ivvt"): b(rng), cal("c_cam_op_in"): b(rng), cal("c_cam_op_ex"): b(rng),
                cal("c_cam_ini_ex"): b(rng)},
    }


TESTS = [
    Case("Acq_Cam_Raw", inputs, returns=(), runs=2000),
    Case("Snapshot_MAF_IVVT", inputs, returns=(), runs=2000),
    Case("Calc_fac_vvt_1", inputs, returns=(), runs=2000),
]
