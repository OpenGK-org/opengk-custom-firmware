"""asw/isapwm.c against the assembly it replaced (isapwm.a66).

The coil fault codes (res_isa_1/res_isa_2) 0, 1, 2, 3 or random; the
diagnosis gates mostly open (each fault flag set about a fifth of the
time, so the fault list and both sides of every gate run); the delays
and limits drawn around each other, the speeds so the deviation falls
above, below and inside the window. The DTC records run as they are on
random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "dd1254e"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def flags(rng, bits, p):
    x = rng.getrandbits(16)
    for b in bits:
        x = x | 1 << b if rng.random() < p else x & ~(1 << b)
    return w(x)


def inputs(rng):
    few = rng.choice((0.0, 0.03, 0.2))
    dly1, dly2 = rng.getrandbits(8), rng.choice((0, 1, rng.getrandbits(16)))
    tmin = rng.getrandbits(8)
    tmax = rng.choice((tmin + rng.randint(1, 60), rng.getrandbits(8))) & 0xFF
    n_sp = rng.getrandbits(13)
    dmax, dmin = rng.getrandbits(9), rng.getrandbits(9)
    v = {ram("res_isa_1"): bytes([rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("res_isa_2"): bytes([rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8)))]),
         ram("vs"): bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))]),
         ram("t_vs_min_diag"): w(rng.getrandbits(16)),
         ram("t_dly_isapwm_diag_1"): bytes([rng.choice((dly1, dly1 - 1 & 0xFF, rng.getrandbits(8)))]),
         ram("tco"): bytes([rng.choice((tmin, tmin + 1, tmax, tmax - 1, rng.getrandbits(8))) & 0xFF]),
         ram("cppwm"): w(rng.getrandbits(16) >> rng.randint(0, 8)),
         ram("t_dly_isapwm_diag"): w(rng.choice((dly2, dly2 - 1, 0, rng.getrandbits(16)))),
         ram("n_sp_is"): w(n_sp),
         ram("n_eng"): w(rng.choice((n_sp + dmax + rng.randint(-2, 2), n_sp - dmin + rng.randint(-2, 2),
                                      n_sp, rng.getrandbits(16)))),
         ram("lv_ecu_stat"): flags(rng, (9, 11), 0.85),
         ram("lv_ct"): flags(rng, (0,), 0.8),
         ram("lv_cdn_diag_maf_dif_ch_int"): flags(rng, (11,), 0.15),
         ram("lv_pl"): flags(rng, (4,), 0.15),
         ram("lv_ast"): flags(rng, (1,), 0.15),
         "cal": {cal("c_t_dly_isapwm_diag_1"): bytes([dly1]), cal("c_t_dly_isapwm_diag_2"): w(dly2),
                 cal("c_tco_min_is_diag"): bytes([tmin]), cal("c_tco_max_is_diag"): bytes([tmax]),
                 cal("c_n_dif_max_diag"): w(dmax), cal("c_n_dif_min_diag"): w(dmin),
                 cal("c_t_vs_min_is_diag"): w(rng.getrandbits(16)),
                 cal("c_maf_max_is_diag"): bytes([rng.choice((0xFF, rng.getrandbits(8)))]),
                 cal("c_cppwm_max_is_diag"): bytes([rng.choice((0xFF, rng.getrandbits(8)))])}}
    for n in ("lv_dur_igc_0_err", "lv_cam_err", "lv_lam_lim_1_err", "lv_cps_err", "lv_iga_tra_knk",
              "lv_er_carb_b4", "lv_ecu_err", "lv_can_bus_off_err"):
        v[ram(n)] = flags(rng, range(16), few)
    return v


TESTS = [Case("Calc_IGC_Dur_Fault", inputs, returns=(), runs=500),
         Case("Nop_ISAPWM_Task", inputs, returns=(), runs=20),
         Case("Calc_ISA_CatHeat", inputs, returns=(), runs=2000),
         Case("Diag_IGC_Dur", inputs, returns=(), runs=10000),
         Case("CanPurge_Set_Close", inputs, returns=(), runs=4000)]
