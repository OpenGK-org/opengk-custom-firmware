"""asw/tam.c against the assembly it replaced (tam.a66).

The temperatures near each other and the clamps (11h, B8h), the timers
near the calibrated counts, the speed near its minimum; the NVM block
(nvm_blk_off/f892) in RAM (page 3, 0D400H) with a random byte at 643H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c52c02a"     # last commit with the assembly version

BLK = 0xD400


def b(rng):
    return rng.choice((0, 1, 2, 0x10, 0x11, 0x12, 0x40, 0x5B, 0xB7, 0xB8, 0xB9, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"), BLK + 0x643: bytes([b(rng)])}
    for n in ("tam", "tia", "tco", "t_tam1", "t_tam2", "vs", "tam_min_diagcp", "nr_pat"):
        v[ram(n)] = bytes([b(rng)])
    for n in ("lv_ecu_stat", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_err_pres_mwss", "lv_maf_puls",
              "lv_err_tps_det", "teg_inci_1_bf_lv_teg_min_thd", "n_C93C", "amp", "eff_iga_av"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_t_tam1", "c_t_tam2", "c_tam_ofs", "c_vs_tam_min"):
        if rng.random() < 0.4:
            c[cal(n)] = bytes([b(rng)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Set_tam_874", 20), ("Acq_TAM", 1000), ("Acq_TAM_2", 6000), ("Calc_TAM_Min_DiagCP_9958", 3000),
          ("Restore_TAM_NVM", 1000), ("NVM_Save_s643", 200), ("Calc_tam_min_diagcp", 500),
          ("Calc_TEG_Cor", 2000), ("Calc_TI_FL", 1000))]
