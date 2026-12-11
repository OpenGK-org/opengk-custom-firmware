"""asw/acp.c against the assembly it replaced (acp.a66).

The pressure voltage sits near the diagnosis limits, the last value near
the new one (a jump over the gradient limit at times), the state 0-3 or
random, the stage points and hysteresis random calibration at times.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "fdedaab"     # last commit with the assembly version

BYTES = ("c_acp_1_cfa", "c_acp_2_cfa", "c_acp_3_cfa", "c_acp_grd_max", "c_acp_hys_1", "c_acp_hys_2",
         "c_acp_hys_3", "c_conf_acp")


def b(rng):
    return rng.choice((0, 1, 0x20, 0x40, 0x60, 0x80, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    v = {ram("conf_acp"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
         ram("state_acp"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("acp"): bytes([b(rng)]), ram("acp_prev"): bytes([b(rng)]),
         ram("v_acp_mes"): rng.choice((0, 0x40, 0x200, 0x3C0, 0x3FF, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")}
    for n in ("lv_fcut_fast", "lv_acp_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in BYTES:
        if rng.random() < 0.3:
            c[cal(n)] = bytes([b(rng)])
    for n in ("c_acp_max_diag", "c_acp_min_diag"):
        if rng.random() < 0.3:
            c[cal(n)] = rng.choice((0, 0x40, 0x3C0, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_Conf_ACP", 200), ("Calc_ACP_State", 200), ("Calc_ACP", 8000), ("Diag_ACP_Sensor", 3000))]
