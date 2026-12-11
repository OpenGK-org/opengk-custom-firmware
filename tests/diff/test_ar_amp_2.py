"""asw/ar/ar_amp_2.c against the assembly it replaced (ar_amp_2.a66).

The controllers' states (the P and I parts, the adaptations, their means)
from small to saturating; the load (pq) around the full-load, part-load
and adaptation limits, the speed and the after-start time around theirs,
the segment counters on and next to their limits; the adaptation and
purge flags random; the part-load estimate's inputs random (its counter
often one below its limit, so it evaluates). The tables are the
calibration's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "6f5ace9"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sword(rng):
    return rng.choice((0, 1, -1, 0x7FFF, -0x8000, rng.randint(-300, 300), rng.getrandbits(16)))


def inputs(rng):
    pqs = {n: rng.getrandbits(12) for n in ("c_pq_amp_ctl", "c_pq_amp_ad", "c_pq_amp_ad_pl",
                                            "c_pq_ar_red_ad_add_max", "c_pq_ar_red_ad_fac_min",
                                            "c_pq_ar_red_ad_fac_max")}
    n32 = rng.getrandbits(8)
    nb = {n: rng.choice((n32, n32 + 1, n32 - 1, rng.getrandbits(8)))
          for n in ("c_n_amp_ad_min", "c_n_amp_ad_max", "c_n_min_amp_ad_pl", "c_n_ar_red_ad_add_min",
                    "c_n_ar_red_ad_add_max", "c_n_ar_red_ad_fac_min", "c_n_ar_red_ad_fac_max")}
    seg, segpl = rng.getrandbits(4), rng.getrandbits(4)
    tast = rng.getrandbits(10)
    v = {ram("pq"): w(rng.choice(list(pqs.values())) + rng.randint(-1, 1)), ram("n_32"): b(n32),
         ram("t_ast"): w(rng.choice((tast, tast - 1, rng.getrandbits(16)))),
         ram("maf_mdl"): w(rng.getrandbits(16)), ram("maf_thr"): w(rng.getrandbits(16)),
         ram("crlc_hfm"): w(rng.getrandbits(16)), ram("ar_red_p_rel_1"): w(rng.getrandbits(16)),
         ram("ar_red_i_rel_1"): w(rng.choice((0, rng.getrandbits(16)))), ram("maf_kgh_mes_sam"): w(rng.getrandbits(16)),
         ram("maf_mdl_dif"): w(sword(rng)), ram("t_seg_av"): w(rng.getrandbits(16)),
         ram("ar_red_dif_i_rel"): w(sword(rng)), ram("ar_red_dif_p_rel"): w(sword(rng)),
         ram("ar_red_ad_fac"): w(sword(rng)), ram("ar_red_ad_add"): w(sword(rng)),
         ram("ar_red_bas"): w(rng.getrandbits(16)), ram("ar_red_dif_i_rel_mmv"): w(sword(rng)),
         ram("amp_mdl_dif_i"): w(sword(rng)), ram("amp_mdl_dif_p"): w(sword(rng)),
         ram("amp_mdl_dif_i_mmv"): w(sword(rng)), ram("amp_ad_dif"): w(sword(rng)),
         ram("amp_ad"): w(rng.getrandbits(16)), ram("amp"): w(rng.getrandbits(16)),
         ram("seg_ctr_amp_ad"): w(rng.choice((seg, seg - 1, rng.getrandbits(16)))),
         ram("seg_ctr_amp_ad_pl"): w(rng.choice((segpl - 1, 0, rng.getrandbits(16)))),
         ram("ar_red_dif_i_rel_hld"): w(sword(rng)), ram("lam_mv_lpf_save"): w(sword(rng)),
         ram("tco"): b(rng.getrandbits(8)), ram("lam_bank_1_lam_up_lam_up_carrier"): w(rng.getrandbits(16)),
         ram("maf_kgh"): w(rng.getrandbits(16)), ram("maf_kgh_mmv"): w(rng.getrandbits(16)),
         ram("ar_red_bas_mmv"): w(rng.getrandbits(16)), ram("map_drv1"): w(sword(rng)),
         ram("tps_av"): w(rng.getrandbits(16)), ram("maf_mdl_con_1"): w(rng.getrandbits(16)),
         ram("maf_fac_ofs"): w(rng.getrandbits(16)), ram("maf_fac_slop"): w(rng.getrandbits(16)),
         ram("map"): w(rng.getrandbits(16)),
         "cal": {**{cal(n): w(x) for n, x in pqs.items()}, **{cal(n): b(x) for n, x in nb.items()},
                 cal("c_seg_ctr_amp_ad"): w(seg), cal("c_seg_ctr_amp_ad_pl"): w(segpl),
                 cal("c_t_ast_ar_red_ctl_deac"): w(tast), cal("c_t_ast_amp_ctl_deac"): w(tast),
                 cal("lc_ar_red_ad_ena"): b(rng.choice((0, 1))),
                 cal("c_map_drv1_max_amp_ad_pl"): w(rng.getrandbits(16)),
                 cal("c_tps_min_amp_ad_pl"): w(rng.getrandbits(12)),
                 cal("c_amp_ad_pl_hys"): w(rng.getrandbits(10))}}
    for n in ("lv_pl", "lv_amp_ad_rst", "lv_cp_set_close", "lv_ct", "lv_cam_ad_di_ivvt", "state_lam_ctl",
              "lv_inh_fsd_cp"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~0x10)
        v[ram("lv_amp_ad_rst")] = w(rng.getrandbits(16) & rng.getrandbits(16) & rng.getrandbits(16))
        v[ram("lv_cp_set_close")] = w((int.from_bytes(v[ram("lv_cp_set_close")], "little") | 0x4000) & ~0x8000)
    if rng.random() < 0.2:
        # the lambda controller's adaptation, its pulsation on the limits
        lo, hi = rng.randint(-500, 0), rng.randint(1, 500)
        v[ram("pq")] = w(0xFFFF)
        v[ram("lv_pl")] = w(int.from_bytes(v[ram("lv_pl")], "little") & ~0x10)
        v[ram("lv_amp_ad_rst")] = w(int.from_bytes(v[ram("lv_amp_ad_rst")], "little") & ~0x60)
        v[ram("lv_cp_set_close")] = w(int.from_bytes(v[ram("lv_cp_set_close")], "little") & ~0x4000)
        v[ram("tco")] = b(0xFF)
        v["cal"][cal("c_tco_thd_amp_ad")] = b(0)
        v[ram("lam_bank_1_lam_up_lam_up_carrier")] = w(int.from_bytes(v[ram("lam_bank_1_lam_up_lam_up_carrier")],
                                                                     "little") | 1)
        v[ram("lv_cam_ad_di_ivvt")] = w(int.from_bytes(v[ram("lv_cam_ad_di_ivvt")], "little") | 0x100)
        v[ram("state_lam_ctl")] = w(int.from_bytes(v[ram("state_lam_ctl")], "little") | 0x20)
        v[ram("lv_inh_fsd_cp")] = w(int.from_bytes(v[ram("lv_inh_fsd_cp")], "little") & ~0x20)
        v["cal"].update({cal("c_ti_lam_maf_puls_min"): w(lo), cal("c_ti_lam_maf_puls_max"): w(hi)})
        v[ram("lam_mv_lpf_save")] = w(rng.choice((lo, hi)) + rng.randint(-1, 1))
    return v


TESTS = [Case("Calc_AMP_Adapt", inputs, returns=(), runs=8000),
         Case("Calc_AR_Red", inputs, returns=(), runs=4000),
         Case("Calc_AMP_Model_PI", inputs, returns=(), runs=4000),
         Case("ReducedArea_Adapt", inputs, returns=(), runs=4000),
         Case("Calc_HFM_TimeConst", inputs, returns=(), runs=1000),
         Case("Calc_AMP_Mdl_Dif_I", inputs, returns=(), runs=1000),
         Case("Calc_MAF_Mdl", inputs, returns=(), runs=500),
         Case("Scale_By_TSegAv", lambda rng: {"R12": rng.choice((0, rng.getrandbits(16))), "R13": sword(rng) & 0xFFFF,
                                              "R14": rng.choice((8, 12)), ram("t_seg_av"): w(rng.getrandbits(16))},
              near=True, runs=2000)]
