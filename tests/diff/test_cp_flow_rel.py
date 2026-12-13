"""asw/cp/cp_flow.c (was asw/di.c) against the assembly it replaced (di.a66, rel.a66 and cp_purge_2.a66).

The dispatcher and each arm, near (cp_deac.c calls the dispatcher with
CALLA, its table reached the arms with JMPI). cp_state 0-7 or random,
cp_tra_state 0, 1, 3, 4, 12 or random; the flow around its limit, the
requested value (cp_vsmdl_8, or the minimum's map when cp_vsmdl_7 is 0)
and the steps (their curves constant in some runs); the purge's fuel flow
around cp_fuel_lim; the lambda difference around the correction band (inverted in some runs) and
the disturbance limit; the disturbance count around its maximum; cl_mmv
around cl_mmv_old; the ramp's wait timer on its limit; lv_fcut_fast
random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "54a0fdb"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=16):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def inputs(rng):
    c = {}
    rel = rng.getrandbits(rng.choice((8, 12, 16)))
    up, dn = rng.getrandbits(rng.choice((4, 8, 12, 16))), rng.getrandbits(rng.choice((4, 8, 12)))
    if rng.random() < 0.6:
        c[cal("ip_rel_flow_inc_cp__maf_cyl")] = w(up) * 6
        c[cal("ip_rel_flow_dec_cp__maf_cyl")] = w(dn) * 6
    lo, hi = -rng.getrandbits(rng.choice((4, 8, 12))), rng.getrandbits(rng.choice((4, 8, 12)))
    if rng.random() < 0.15:
        lo, hi = hi, lo     # the band inverted
    mx = rng.getrandbits(rng.choice((4, 8, 12)))
    c[cal("c_lam_cor_min_cp")] = w(lo)
    c[cal("c_lam_cor_max_cp")] = w(hi)
    c[cal("c_lam_dif_max_cp")] = w(rng.choice((mx, 0, 0x8000, rng.getrandbits(16))))
    lam = rng.randint(-0x4000, 0x4000)
    off = rng.choice((lo, lo + 1, hi, hi + 1, hi + mx, hi + mx + 1, lo - mx, lo - mx - 1,
                      rng.randint(-0x8000, 0x7FFF)))
    cf92, ps = rng.getrandbits(8), rng.choice((0, rng.getrandbits(8)))
    cmax = rng.getrandbits(8)
    c[cal("c_lam_p_ctr_max_cp")] = b(rng.choice((cmax, (cf92 - ps) & 0xFF, (cf92 - ps + 1) & 0xFF)))
    tw = rng.getrandbits(16)
    c[cal("c_t_wait_ramp_open")] = w(rng.choice((tw + 1, tw + 2, tw, 0, rng.getrandbits(16))))
    cf10 = rng.choice((0, rng.getrandbits(15), -rng.getrandbits(15)))
    cl = rng.getrandbits(16)
    v = {ram("cp_state"): w(rng.choice((0, 1, 2, 2, 3, 3, 4, 5, 6, 7, rng.getrandbits(16)))),
         ram("cp_tra_state"): w(rng.choice((0, 1, 3, 4, 12, 2, rng.getrandbits(16)))),
         ram("rel_flow_cps"): w(rel), ram("cp_flow_lim"): w(near(rng, rel)),
         ram("cp_vsmdl_7"): w(rng.choice((0, 0, rng.getrandbits(16)))),
         ram("cp_vsmdl_8"): w(rng.choice((rel, rel + up, rel - dn, rel + up + 1, rel - dn - 1,
                                          rng.getrandbits(16)))),
         ram("cp_fuel_lim"): w(cf10), ram("fuel_flow_cp"): w(near(rng, cf10)),
         ram("lam_p_ctr_save"): b(cf92), ram("lam_p_sum_cp"): b(ps),
         ram("lam_bank_1_lam_up_ti_lam"): w(lam), ram("cp_flow"): w(lam + off),
         ram("ti_lam_cp_mmv"): w(rng.choice((lam, rng.getrandbits(16)))),
         ram("cl_mmv"): w(cl), ram("cl_mmv_old"): w(near(rng, cl)),
         ram("fuel_flow_add_ad_cp"): w(rng.choice((0, rng.getrandbits(16)))),
         ram("t_wait_ramp_open"): w(tw), ram("lv_fcut_fast"): w(rng.getrandbits(16)),
         "cal": c}
    for n in ("rel_flow_cps_old", "rel_flow_cps_dly_mmv", "maf_cyl", "maf_dly_mmv", "n_32", "maf_word_byte_1_",
              "ti_lam_cp_1", "lam_dif_cp"):
        v[ram(n)] = w(rng.getrandbits(16)) if n not in ("n_32", "maf_word_byte_1_") else b(rng.getrandbits(8))
    return v


TESTS = [Case(f, inputs, returns=(), runs=r, near=True) for f, r in
         (("CanPurge_Calc_RelFlow", 3000), ("CanPurge_Calc_Flow_4", 1000), ("CanPurge_Calc_Flow_3", 3000),
          ("CanPurge_Calc_Flow", 4000), ("CanPurge_Calc_LamDif", 1000), ("CanPurge_Calc_LamDif_2", 1000),
          ("CanPurge_Ramp_Open", 1000))]
