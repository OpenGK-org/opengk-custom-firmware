"""asw/diag/diag_s582.c against the assembly it replaced (diag_s582.a66).

The NVM block (diag_f890/f892) is in RAM (page 3, 0D400H; the offset's
bits 14/15 either way). The cam reference's high byte (g_f6d1) around the
initial one (c_cam_ini_in) +/- c_cam_hys_ref_ivvt, the other byte equal
or not, the pending flag and tolerance 0 or not, so both sets of copies
are saved. Every elevated write is compared (watch); the sum's source on
the stack is left out (compiler issue 36). Calc_Cam_Hys_Ref, a static
function in the C, is tested through its one caller.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "eb403e8"     # last commit with the assembly version

BLK = 0xD400


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    ini, hys = rng.getrandbits(8), rng.getrandbits(5)
    ref = rng.choice((ini, ini + hys, ini + hys + 1, ini - hys, ini - hys - 1, rng.getrandbits(8))) & 0xFF
    return {ram("diag_f890"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
            ram("diag_f892"): (3).to_bytes(2, "little"),
            ram("g_f6d1"): b(ref), ram("g_f6d3"): b(rng.choice((ref, rng.getrandbits(8)))),
            ram("lv_cam_ad_save_in_1"): b(rng.choice((0, 1, rng.getrandbits(8)))),
            ram("lv_cam_ad_avl_nvmy_ivvt"): rng.getrandbits(16).to_bytes(2, "little"),
            "cal": {cal("c_cam_ini_in"): b(ini), cal("c_cam_hys_ref_ivvt"): b(hys),
                    cal("c_tol_tooth_off_cam_in"): b(rng.choice((0, 1, rng.getrandbits(8))))}}


TESTS = [Case("NVM_Save_s582_CamAd", inputs, returns=(), runs=2000, ram_mask=[(0xE7A4, 0xE7A6)],
              watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),))]
