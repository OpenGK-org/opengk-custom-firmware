"""asw/slv/slv_mec.c against the assembly it replaced (slv_mec.a66).

The pattern requests 0-8 or random, pat_inh_iv around them; the output
stage flags (dtc_cond_s1..s3, dtc_cond_s_any bit 15) and the inhibits drawn
so each fault code occurs; Diag_DTC_SLV_IVVT's code in R12 (0, 10h, 11h, 12h,
14h or random), its delay around c_dly_diag_slv_ivvt, the stored fault
byte and the limp-home limits around each other. Diag_DTC_SLV_IVVT's USR0
result is compared. The DTC record runs as it is on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8e6953b"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    pat = lambda: b(rng.choice((0, 1, 2, 4, 8, rng.getrandbits(4), rng.getrandbits(8))))  # noqa: E731
    dly, amin, tmin, vmax = (rng.getrandbits(8) for _ in range(4))
    v = {ram("nr_pat_sel_cyl"): pat(), ram("nr_pat_eng_rev"): pat(), ram("nr_pat_scc"): pat(),
         ram("pat_inh_iv"): pat(), ram("nr_pat"): pat(),
         ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt"): b(rng.choice((0, 0, 0, 1))),
         ram("ivvt_in_1_struct_ctl_ivvt_lv_inh_ctl_diag_slv_ivvt"): b(rng.choice((0, 0, 0, 1))),
         ram("dbc_slv_ivvt"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("t_dly_diag_ivvt"): b(rng.choice((dly, dly - 1, 0, rng.getrandbits(8)))),
         ram("dtc_abc_slv_ivvt"): b(rng.choice((amin, amin - 1, rng.getrandbits(8)))),
         ram("dtc_rec_slv_ivvt"): b(rng.getrandbits(8)),
         ram("tco"): b(rng.choice((tmin, tmin - 1, rng.getrandbits(8)))),
         ram("vs"): b(rng.choice((vmax, vmax + 1, rng.getrandbits(8)))),
         ram("vb"): b(rng.getrandbits(8)), ram("t_ast"): w(rng.getrandbits(16)),
         "R12": rng.choice((0, 0x10, 0x11, 0x12, 0x14, rng.getrandbits(8))),
         "cal": {cal("c_dly_diag_slv_ivvt"): b(dly), cal("c_abc_min_slv_ivvt_scg_lih"): b(amin),
                 cal("c_tco_min_slv_ivvt_scg_lih"): b(tmin), cal("c_vs_max_slv_ivvt_scg_lih"): b(vmax),
                 cal("lc_ocv_diag_es"): b(rng.choice((0, 0, 1)))}}
    for n in ("ivvt_in_1_struct_diag_mec_ivvt_lv_err_ad_mec_ref_ivvt",
              "ivvt_in_1_struct_diag_mec_ivvt_lv_err_cam_dif_ivvt",
              "ivvt_in_1_struct_diag_mec_ivvt_lv_err_tooth_off"):
        v[ram(n)] = b(rng.choice((0, 0, 0, 1)))
    for n in ("lv_ecu_stat", "lv_pl", "lv_iga_tra_knk", "lv_diag_trip_avl_ivvt", "dtc_cond_s_any", "dtc_cond_s1",
              "dtc_cond_s2", "dtc_cond_s3", "lv_acp_err", "lv_cam_err", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Calc_Inj_Pattern", inputs, returns=(), runs=3000),
         Case("Diag_IVVT_Elec_Slv", inputs, returns=(), runs=5000),
         Case("Diag_IVVT_Trip_d62c", inputs, returns=(), runs=1000),
         Case("Diag_DTC_SLV_IVVT", inputs, returns=("USR0",), runs=5000),
         Case("Diag_IVVT_Mec_Eval", inputs, returns=(), runs=3000)]
