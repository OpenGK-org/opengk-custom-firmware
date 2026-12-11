"""Part of asw/diagcp/diagcp_intr.c against diagcp_intr.a66, which it came from.

The fault words clear in most runs (one random bit set in some), the
diagnosis state 0-12 or random, eol_state 1 or not, the purge state 0, 3,
4 or random; the minimum air temperature, the EOL purge value, the
vehicle speed, the times, the tank pressure and the purge values on their
limits, and in a third of the runs every start condition met but one on
its limit; the ring indexes of Queue_DiagCP_Evap_Counters 0-31, equal or one apart.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with these in diagcp_intr.a66

FAULTS = ("lv_cam_err", "lv_lam_lim_1_err", "lv_dur_igc_0_err", "lv_ecu_err", "lv_cps_err", "lv_er_carb_b4")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=16):
    return rng.choice((x - 1, x, x, x + 1, rng.getrandbits(bits))) & ((1 << bits) - 1)


def inputs(rng):
    c = {}
    v = {}
    for n in FAULTS:
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        # no fault, or one
        for n in FAULTS:
            v[ram(n)] = w(0)
        v[ram("dtc_abc_dtp_con")] = b(0)
        r = rng.random()
        if r < 0.3:
            v[ram(rng.choice(FAULTS))] = w(1 << rng.randint(0, 15))
        elif r < 0.4:
            v[ram("dtc_abc_dtp_con")] = b(1)
    else:
        v[ram("dtc_abc_dtp_con")] = b(rng.choice((0, 1)))
    for k, n, bits in (("c_tam_min_diagcp", "tam_min_diagcp", 8), ("c_cl_mmv_max_eol", "cl_mmv_diagcp", 16),
                       ("c_vs_max_diagcp", "vs_rr", 8), ("c_cl_mmv_pl_diagcp", "cl_mmv", 16),
                       ("c_rel_flow_min_cp_diagcp", "rel_flow_cps", 16),
                       ("c_maf_fac_alti_max_diagcp", "maf_fac_alti_mmv", 8), ("c_ti_tco_ad_min", "tco", 8),
                       ("c_cl_mmv_norm_diagcp_max", "cl_mmv_norm_purge_end", 16)):
        x = rng.getrandbits(bits)
        c[cal(k)] = (b if bits == 8 else w)(x)
        v[ram(n)] = (b if bits == 8 else w)(near(rng, x, bits))
    c[cal("c_cl_mmv_norm_diagcp")] = w(rng.choice((int.from_bytes(v[ram("cl_mmv")], "little"),
                                                   int.from_bytes(v[ram("cl_mmv_norm_purge_end")], "little"),
                                                   rng.getrandbits(16))))
    if rng.random() < 0.3:
        v[ram("vs_rr")] = b(0)
    tast = rng.getrandbits(16)
    v[ram("t_ast")] = w(tast)
    c[cal("c_t_min_diagcp")] = w(near(rng, tast))
    v[ram("t_ast_min_cp")] = w(near(rng, tast))
    dtp = rng.randint(-0x400, 0x400)
    v[ram("dtp_sword")] = w(dtp)
    c[cal("c_dtp_max_diagcp")] = w(rng.choice((dtp, dtp + 1, dtp + 0x100, rng.getrandbits(16))))
    c[cal("c_dtp_min_diagcp")] = w(rng.choice((dtp, dtp - 1, dtp - 0x100, rng.getrandbits(16))))
    wr = rng.getrandbits(5)
    v.update({ram("state_diagcp"): b(rng.choice((0, 0, 1, 7, 8, 8, 9, 10, 11, 12, rng.getrandbits(8)))),
              ram("eol_state_diagcp"): b(rng.choice((1, 0, 2, rng.getrandbits(8)))),
              ram("cp_state"): w(rng.choice((0, 3, 4, 4, 1, rng.getrandbits(16)))),
              ram("t_pl_diagcp"): w(rng.choice((0, 0, 1, rng.getrandbits(16)))),
              ram("tq_mid_wr"): b(wr), ram("tq_mid_rd"): b(rng.choice(((wr + 1) & 31, wr, rng.getrandbits(5)))),
              "cal": c})
    for n in ("lv_ecu_stat", "lv_cp_set_close", "lv_err_maf_tps_ratio_2", "lv_diagcp_cdn_nok",
              "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_err_pres_mwss", "lv_fcut_fast"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        # past the entry gates
        for n, bit in (("lv_cdn_diag_maf_dif_ch_int", 0x800), ("lv_pl", 0x10), ("lv_err_maf_tps_ratio_2", 0x400)):
            v[ram(n)] = w(int.from_bytes(v[ram(n)], "little") & ~bit)
        v[ram("lv_ecu_stat")] = w(int.from_bytes(v[ram("lv_ecu_stat")], "little") | 0x1000)
        v[ram("lv_cp_set_close")] = w(int.from_bytes(v[ram("lv_cp_set_close")], "little") & ~0x40)
        v[ram("lam_bank_1_lam_up_lam_up_carrier")] = w(rng.getrandbits(16) | 1)
    if rng.random() < 0.35:
        # the diagnosis about to start: every condition met but the one on
        # its limit
        for n in FAULTS:
            v[ram(n)] = w(0)
        v[ram("dtc_abc_dtp_con")] = b(0)
        for n, clr, st in (("lv_cdn_diag_maf_dif_ch_int", 0x800, 0), ("lv_pl", 0x10, 0),
                           ("lv_err_maf_tps_ratio_2", 0x400, 0), ("lv_cp_set_close", 0x40, 0),
                           ("lv_diagcp_cdn_nok", 0x3, 0), ("lv_ecu_stat", 0, 0x1000), ("lv_err_pres_mwss", 0x800, 0)):
            v[ram(n)] = w(int.from_bytes(v[ram(n)], "little") & ~clr | st)
        v[ram("lam_bank_1_lam_up_lam_up_carrier")] = w(rng.getrandbits(16) | 1)
        v[ram("eol_state_diagcp")] = b(0)
        c[cal("c_tam_min_diagcp")] = b(0)
        v[ram("vs_rr")] = b(0)
        c[cal("c_vs_max_diagcp")] = b(1)
        v[ram("state_diagcp")] = b(0)
        v[ram("t_pl_diagcp")] = w(0)
        v[ram("cp_state")] = w(4)
        x = rng.getrandbits(8)
        v[ram("maf_fac_alti_mmv")] = b(0xFF)
        c[cal("c_maf_fac_alti_max_diagcp")] = b(0)
        v[ram("tco")] = b(0xFF)
        c[cal("c_ti_tco_ad_min")] = b(0)
        v[ram("t_ast")] = w(0xFFFF)
        c[cal("c_t_min_diagcp")] = w(0)
        dtp = rng.randint(-0x400, 0x400)
        v[ram("dtp_sword")] = w(dtp)
        c[cal("c_dtp_max_diagcp")] = w(dtp + 1)
        c[cal("c_dtp_min_diagcp")] = w(dtp - 1)
        cl = rng.getrandbits(16)
        v[ram("cl_mmv")] = w(cl)
        c[cal("c_cl_mmv_norm_diagcp_max")] = w(cl)
        which = rng.randrange(5)
        if which == 0:
            v[ram("tco")] = b(x)
            c[cal("c_ti_tco_ad_min")] = b(rng.choice((x, x - 1)))
        elif which == 1:
            c[cal("c_dtp_max_diagcp")] = w(rng.choice((dtp, dtp + 1)))
        elif which == 2:
            c[cal("c_dtp_min_diagcp")] = w(rng.choice((dtp, dtp - 1)))
        elif which == 3:
            c[cal("c_cl_mmv_norm_diagcp_max")] = w(rng.choice((cl, cl - 1)))
        else:
            # the purge state not 4: the end-of-purge value instead
            v[ram("cp_state")] = w(1)
            pe = rng.getrandbits(16)
            v[ram("cl_mmv_norm_purge_end")] = w(pe)
            c[cal("c_cl_mmv_norm_diagcp_max")] = w(rng.choice((pe, pe - 1)))
            v[ram("lv_fcut_fast")] = w(int.from_bytes(v[ram("lv_fcut_fast")], "little") | 0x200)
    return v


TESTS = [Case("Queue_DiagCP_Evap_Counters", inputs, returns=(), runs=300),
         Case("DiagCP_IntrState", inputs, returns=("RL4",), near=True, runs=4000),
         Case("DiagCP_CDN_Check", inputs, returns=(), near=True, runs=8000)]
