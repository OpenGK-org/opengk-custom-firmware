"""asw/ivvt/ivvt_clc.c against the assembly it replaced (ivvt_clc.a66).

The state words are the IVVT states and transitions (0-4, 3, 8, 0BH or
others), the set point bytes of the structure at 0CBCEH and the inhibit
byte random (often 0), the flag words random, the calibration of the
start value and limits random. The maps are the image's, except the
source map (descriptor 4538H, data at 98E1BH), set to each source.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

STRUCT = 0xCBC8                 # 0CBC8H-0CBEFH: the set point structure and its neighbours


def inputs(rng):
    v = {STRUCT: rng.randbytes(0x28)}
    v[ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt")] = bytes([rng.choice((0, 0, 0, 1, rng.getrandbits(8)))])
    v[ram("ivvt_in_struct_sp_add_ivvt_lv_cam_sp_add_ivvt")] = bytes([rng.choice((0, 1))])
    v[ram("state_ivvt")] = rng.choice((0, 1, 2, 2, 2, 3, 4, 4, 0x102)).to_bytes(2, "little")
    v[ram("state_ivvt_tran")] = rng.choice((0, 3, 8, 0x0B, 5, 0x103, rng.getrandbits(16))).to_bytes(2, "little")
    v[ram("ivvt_in_1_struct_ctl_ivvt_state_ivvt_act")] = rng.choice((3, 0, 0x103, 2)).to_bytes(2, "little")
    v[ram("st_tran_last_ivvt")] = bytes([rng.choice((0, 3, 8, 0x0B, rng.getrandbits(8)))])
    v[ram("lgrd_on_ivvt")] = bytes([rng.choice((0, 1, rng.getrandbits(8)))])
    for n in ("lv_cdn_diag_maf_dif_ch_int", "lv_dc_rbm", "lv_ct", "lv_cam_ad_di_ivvt",
              "n_C93C", "maf_ivvt", "maf_ivvt_z1", "maf_ivvt_z2", "tmr_ivvt_lgrd"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    for n in ("pv_av", "tco", "tco_st"):
        v[ram(n)] = bytes([rng.getrandbits(8)])
    c = {}
    for n in ("c_cam_adj_rng_max_in", "c_cam_ini_in", "c_cam_sp_dif_adh_ivvt",
              "c_cam_sp_dif_max_ivvt", "c_cam_sp_hys_neut_ivvt_in", "c_t_cam_sp_lgrd_ivvt",
              "lc_maf_ivvt_grd_conf"):
        if rng.random() < 0.5:
            c[cal(n)] = bytes([rng.choice((0, 1, 0x20, 0x80, 0xFF, rng.getrandbits(8)))])
    if rng.random() < 0.5:
        c[cal("c_cam_sp_as_ivvt_in")] = rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFF0, rng.getrandbits(16))).to_bytes(2, "little")
    if rng.random() < 0.5:      # the source map (data at 26H:0E1BH): the other sources
        c[0x98E1B] = bytes([rng.choice((0, 1, 2))] * 4)
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_Cam_Sp_Clc", 500), ("Calc_IVVT_CamSp_Clc_2", 200), ("Calc_Cam_Sp_Ctl", 8000),
          ("Calc_IVVT_CamSp_Fac", 300), ("Reset_Lgrd_On_IVVT", 20))]
