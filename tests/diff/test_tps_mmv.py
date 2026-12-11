"""asw/tps/tps_mmv.c against the assembly it replaced (tps_mmv.a66).

The adaptation word (its high byte tps_ad_mmv_is_byte_1_) and its last value near
the calibrated maximum; the throttle near its idle limit; the NVM block
(nvm_blk_off/f892) in RAM (page 3, 0D400H) with the two bytes at 1B0H and
mostly their xor_routine sum at 1B2H (see test_mem_cppwm).
NVM_Save_s1b0's recorded source address (bl_exec_src_ptr) and the sum
it points at are compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "ce6799f"     # last commit with the assembly version

BLK = 0xD400


def b(rng):
    return rng.choice((0, 1, 0x10, 0x20, 0x30, 0x80, 0xFF, rng.getrandbits(8)))


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little"),
         ram("conf_ad_rst"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         ram("tps_ad_mmv_is"): bytes([rng.getrandbits(8), b(rng)]),
         ram("lv_tps_f798"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("lv_tps_fa7e"): rng.getrandbits(16).to_bytes(2, "little"),
         ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)])}
    for n in ("tps", "tps_mes", "tps_mes_diag", "vs"):
        v[ram(n)] = bytes([b(rng)])
    data = bytes([rng.getrandbits(8), b(rng)])
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x1B0] = data + s.to_bytes(2, "little")
    for n in ("lv_pl", "can_fd58", "lv_cam_err"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_tps_ad_crlc", "c_tps_add", "c_tps_is", "c_tps_max_is", "c_tps_mes_min_diag"):
        if rng.random() < 0.3:
            c[cal(n)] = bytes([b(rng)])
    if c:
        v["cal"] = c
    return v


TESTS = [Case("Learn_TPS_AdMmv_IS", inputs, returns=(), runs=5000),
         Case("Restore_TPS_AdMmv_IS", inputs, returns=(), runs=4000),
         Case("Calc_TPS_AD_MMV_IS", inputs, returns=(), runs=3000),
         Case("NVM_Save_s1b0", inputs, returns=(), runs=300, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),))]
