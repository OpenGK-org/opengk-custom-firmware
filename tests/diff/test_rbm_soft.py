"""asw/rbm/rbm_soft.c against the assembly it replaced (rbm_soft.a66).

The 19 monitors' structures (0CF1AH.., 6 bytes each: numerator,
denominator, flags) with the ratios near FFFFh in some runs and the flags
random; their conditions at 0C370H random; the drive cycle's timers around
their calibrated limits, ambient and pressure on their limits, the
prescaler 8-10, the counters near FFFFh; OBD on mostly. The NVM restore
and the inhibit routines run as they are (the NVM block in RAM at 0E000H,
as in test_diag_s4c2).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7a98ab0"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    ctr = lambda: rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(8), rng.getrandbits(16)))  # noqa: E731
    mons = b"".join(w(ctr()) + w(ctr()) + b(rng.getrandbits(8)) + b(rng.getrandbits(8)) for _ in range(19))
    cw = {n: rng.getrandbits(rng.choice((4, 8, 16))) for n in ("c_t_ast_rbm", "c_t_vs_rbm", "c_t_is_rbm",
                                                               "c_vs_thd_rbm", "c_vs_thd_is_cdn_rbm",
                                                               "c_amp_min_rbm", "c_dly_ast_rbm")}
    tam = rng.getrandbits(8)
    v = {0xCF1A: mons, 0xC370: bytes(rng.getrandbits(8) for _ in range(19)),
         ram("state_dc_rbm"): b(rng.getrandbits(8)),
         ram("t_ast_rbm"): w(rng.choice((cw["c_t_ast_rbm"], cw["c_t_ast_rbm"] - 1, rng.getrandbits(16)))),
         ram("t_vs_rbm"): w(rng.choice((cw["c_t_vs_rbm"], cw["c_t_vs_rbm"] - 1, rng.getrandbits(16)))),
         ram("t_is_rbm"): w(rng.choice((cw["c_t_is_rbm"], cw["c_t_is_rbm"] - 1, rng.getrandbits(16)))),
         ram("t_is"): w(rng.getrandbits(16)),
         ram("vs_rbm"): w(rng.choice((cw["c_vs_thd_rbm"], cw["c_vs_thd_is_cdn_rbm"], rng.getrandbits(16)))),
         ram("amp"): w(rng.choice((cw["c_amp_min_rbm"], cw["c_amp_min_rbm"] + 1, rng.getrandbits(16)))),
         ram("tam"): b(rng.choice((tam, tam - 1, rng.getrandbits(8)))),
         ram("pv_av"): b(rng.getrandbits(8)),
         ram("t_ast"): w(rng.choice((cw["c_dly_ast_rbm"], cw["c_dly_ast_rbm"] - 1, rng.getrandbits(16)))),
         ram("ctr_igk_cyc_rbm"): w(ctr()), ram("ctr_cdn_obd_rbm"): w(ctr()),
         ram("cnt_prescale_rbm"): b(rng.choice((8, 9, 10, rng.getrandbits(8)))),
         ram("nvm_blk_off"): w((0xE000 & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         "cal": {**{cal(n): w(x) for n, x in cw.items()}, cal("c_tam_min_rbm"): b(tam),
                 cal("c_pv_av_is_rbm"): b(rng.getrandbits(8))}}
    for n in ("obd_sf", "lv_dc_rbm", "lv_cat_diag_inh_1", "lv_cdn_diag_maf_dif_ch_int"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.8:
        v[ram("obd_sf")] = w(int.from_bytes(v[ram("obd_sf")], "little") | 0x2000)
        v[ram("lv_cat_diag_inh_1")] = w(int.from_bytes(v[ram("lv_cat_diag_inh_1")], "little") & ~0x4000)
    return v


TESTS = [Case("RBM_Inc_IgnCyc_Ctr", inputs, returns=(), runs=4000),
         Case("Calc_RBM_State", inputs, returns=(), runs=6000),
         Case("Calc_RBM_DriveCond", inputs, returns=(), runs=1000),
         Case("RBM_Inc_CDN_Ctr", inputs, returns=(), runs=300),
         Case("Reset_RBM_Soft", inputs, returns=(), runs=1000),
         Case("Reset_RBM_Full", inputs, returns=(), runs=300)]
