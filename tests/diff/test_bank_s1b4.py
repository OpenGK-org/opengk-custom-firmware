"""asw/bank/bank_s1b4.c against the assembly it replaced (bank_s1b4.a66).

The NVM block (diag_f890/f892) is in RAM (page 3, 0D400H), as in
test_diag_s5c6: 12 bytes at 1B4H, mostly with their xor_routine sum at
1C0H, the offset and factor words drawn around their calibrated limits.
conf_lam, conf_cat_eff and conf_ad_rst 0, 1, 2 or random; can_fd58 bit 2
and lv_pl bit 12 random. The save's recorded source address
(bl_exec_src_ptr) is left out (compiler issue 36); it runs
Calc_Ctr_Stop_FSD_2 and Filt_Lam_Dly_I_Ad on random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "581a308"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    lims = [rng.randint(-0x4000, 0x4000) for _ in range(4)]
    amin, amax, fmin, fmax = min(lims[:2]), max(lims[:2]), min(lims[2:]), max(lims[2:])
    near = lambda x: x + rng.randint(-1, 1) if rng.random() < 0.6 else rng.getrandbits(16)  # noqa: E731
    data = (w(near(rng.choice((amin, amax)))) + w(near(rng.choice((fmin, fmax)))) +
            bytes(rng.getrandbits(8) for _ in range(8)))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    small = lambda: bytes([rng.choice((0, 1, 1, 2, rng.getrandbits(8)))])  # noqa: E731
    return {ram("diag_f890"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))),
            ram("diag_f892"): w(3),
            BLK + 0x1B4: data + w(s),
            ram("conf_lam"): small(), ram("conf_cat_eff"): small(), ram("conf_ad_rst"): small(),
            ram("can_fd58"): w(rng.getrandbits(16)), ram("lv_pl"): w(rng.getrandbits(16)),
            ram("lv_conf_mis"): w(rng.getrandbits(16)),
            "cal": {cal("c_ti_ad_add_min"): w(amin), cal("c_ti_ad_add_max"): w(amax),
                    cal("c_ti_ad_fac_min"): w(fmin), cal("c_ti_ad_fac_max"): w(fmax),
                    cal("c_conf_cat_eff"): small()}}


M = [(0xE7A4, 0xE7A6)]
TESTS = [Case("LamAdapt_TI_NVM_Restore", inputs, returns=(), runs=5000),
         Case("Reset_ctr_cold_st_b96", inputs, returns=(), runs=100),
         Case("Lam_Adapt_Init_NVM", inputs, returns=(), runs=1000),
         Case("NVM_Save_s1b4", inputs, returns=(), runs=1000, ram_mask=M, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("Calc_Conf_CatEff", inputs, returns=(), runs=500)]
