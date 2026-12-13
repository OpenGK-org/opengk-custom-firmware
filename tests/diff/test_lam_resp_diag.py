"""asw/lam/lam_resp_diag.c (was asw/cycnr.c) against the assembly it replaced (cycnr.a66).

p_lam_bank1 points to a structure in RAM (0CE00H; 0D800H and up is
flash). The gates (state_cat_diag bits 0/1 clear, state_lam_ctl2 bit 13,
lv_cat_diag_inh_1 bit 4) mostly open; the front signal against its lean
and rich thresholds and the last value with the hysteresis, including
exactly on them; the period counters around c_sum_cycnr_min_diag and
c_sum_cyc_min_diag (so the ratios and the DTCs run), the sums and the
adaptation words from small to saturating; the map values sometimes 0
(the 7FH ratio). The DTC routines run as they are on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "334868d"     # last commit with the assembly version

BANK = 0xCE00


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def word(rng):
    return rng.choice((0, 1, 2, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(8), rng.getrandbits(16)))


def inputs(rng):
    lean, rich, hys = rng.getrandbits(9), 0x200 + rng.getrandbits(9), rng.getrandbits(6)
    nmin, cmin = rng.getrandbits(4), rng.getrandbits(4)
    sig = rng.choice((lean - 1, lean, rich, rich + 1, (lean + rich) // 2, rng.getrandbits(10)))
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x6A: w(sig), BANK + 0x158: w(rich), BANK + 0x15A: w(lean),
         BANK + 0x14C: w(rng.choice((sig - hys, sig + hys, sig, rng.getrandbits(10)))),
         BANK + 0x14A: b(rng.choice((0, 1, 2, 1, 2, rng.getrandbits(8)))),
         BANK + 0x15C: w(rng.choice((0, 1, rng.getrandbits(8), 0xFFFF))),
         BANK + 0x15E: w(rng.choice((nmin, nmin + 1, rng.getrandbits(5)))),
         BANK + 0x160: w(rng.choice((nmin, nmin + 1, rng.getrandbits(5)))),
         BANK + 0x14E: w(rng.choice((cmin, cmin + 1, rng.getrandbits(5)))),
         BANK + 0x176: w(rng.choice((0xFFFE, 0xFFFF, rng.getrandbits(16)))),
         BANK + 0x178: b(rng.choice((9, 10, rng.getrandbits(8)))),
         BANK + 0x6D: b(rng.getrandbits(8)), BANK + 0x6E: b(rng.getrandbits(8)),
         BANK + 0x4A: w(word(rng)),
         ram("maf_kgh"): w(rng.getrandbits(16)), ram("maf_word"): w(rng.getrandbits(16)),
         ram("n_32"): b(rng.getrandbits(8)),
         "cal": {cal("c_vls_hys"): w(hys), cal("c_sum_cycnr_min_diag"): w(nmin), cal("c_sum_cyc_min_diag"): w(cmin),
                 cal("c_fac_t_dly_i_ad_ls_frq_diag"): b(rng.getrandbits(8)),
                 cal("c_t_ls_frq_diag"): w(rng.getrandbits(16)),
                 cal("c_t_dly_i_ad_ls_frq_diag_max"): w(word(rng)),
                 cal("c_vls_cycnr_dif_min"): b(-rng.getrandbits(6)), cal("c_vls_cycnr_dif_max"): b(rng.getrandbits(6)),
                 cal("c_vls_cyc_dif_min"): b(-rng.getrandbits(6)), cal("c_vls_cyc_dif_max"): b(rng.getrandbits(6)),
                 cal("c_vls_cycnr_afl_ratio_mv_max"): b(rng.getrandbits(8)),
                 cal("c_vls_cycnr_afr_ratio_mv_max"): b(rng.getrandbits(8)),
                 cal("c_vls_cyc_afl_ratio_mv_max"): b(rng.getrandbits(8)),
                 cal("c_vls_cyc_afr_ratio_mv_max"): b(rng.getrandbits(8))}}
    for k in range(0x162, 0x176, 2):
        v[BANK + k] = w(word(rng))
    for k in (0x28, 0x2C, 0x2E, 0x30, 0x32, 0x150, 0x152, 0x154, 0x156):
        v[BANK + k] = w(word(rng) if rng.random() < 0.7 else 0)
    for n in ("state_cat_diag", "state_lam_ctl2", "lv_cat_diag_inh_1", "lv_ecu_stat", "lv_cam_ad_di_ivvt",
              "lv_act_diagcps"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.85:
        v[ram("state_cat_diag")] = w(int.from_bytes(v[ram("state_cat_diag")], "little") & ~3)
        v[ram("state_lam_ctl2")] = w(int.from_bytes(v[ram("state_lam_ctl2")], "little") | 0x2000)
        v[ram("lv_cat_diag_inh_1")] = w(int.from_bytes(v[ram("lv_cat_diag_inh_1")], "little") | 0x10)
    return v


TESTS = [Case("DiagCP_SetActive", inputs, returns=(), runs=10000),
         Case("Set_lv_act_diagcps", inputs, returns=(), runs=8000),
         Case("Calc_T_LS_Frq_Diag", inputs, returns=(), runs=2000)]
