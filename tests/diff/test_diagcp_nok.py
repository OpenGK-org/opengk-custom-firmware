"""asw/diagcp/diagcp_nok.c against the assembly it replaced (diagcp_nok.a66).

conf_diagcp/conf_cp and their calibrated coding are 0-2 or random; the
callees run as they are, with the pressure ring index 0-15 (see
test_sw_pump_2).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "431bd21"     # last commit with the assembly version


def inputs(rng):
    v = {ram("conf_diagcp"): bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))]),
         ram("conf_cp"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("idx_cp_prs_ring"): bytes([rng.randrange(16)])}
    for n in ("state_out_req", "lv_err_maf_tps_ratio_2", "lv_diagcp_cdn_nok", "lv_act_diagcps"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    if rng.random() < 0.6:
        v["cal"] = {cal("c_conf_diagcp"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))])}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Reset_lv_err_maf_tps_ratio_2_110", 50), ("ClrBits_lv_diagcp_cdn_nok_116", 50),
          ("DiagCP_Set_Config", 2000), ("DiagCP_Precond", 1000), ("Reset_lv_diagcp_cdn_nok_1f8", 50),
          ("DiagCP_Collect_Samples", 1000), ("DiagCP_Collect_Reset", 500))]
