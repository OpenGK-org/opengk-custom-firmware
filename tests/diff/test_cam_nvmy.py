"""asw/cam/cam_nvmy.c against the assembly it replaced (cam_nvmy.a66).

p_ivvt_cam_m at the intake cam structure (0CADAH) as the firmware keeps
it (see test_ivvt_cam_3); the measurement at +14H and the previous two
near each other so the differences fall on both sides of the limits (set
in calibration), the request counter 0, 1 or random. The NVM block
(nvm_blk_off/f892) in RAM at 0D400H (the offset's bits 14/15 either way):
26H bytes at 582H mostly with their xor_routine sum at 5A8H; cam_ref_ivvt_in_1_byte_1_,
cam_ad_ivvt_in_1_byte_1_ and the reference correction drawn so both edge averages meet 0.
Calc_Cam_Ref_Edges and the reset path run IVVT_Save_CamDif as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "126aa97"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    cam = rng.getrandbits(8)
    near = lambda: b(cam + rng.randint(-0x30, 0x30) if rng.random() < 0.7 else rng.getrandbits(8))  # noqa: E731
    data = bytes(rng.getrandbits(8) for _ in range(0x25)) + b(rng.choice((0, 1)))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    f6d1 = rng.getrandbits(8)
    return {ram("p_ivvt_cam_m"): w(0xCADA), 0xCADA + 0x14: b(cam),
            ram("cam_nvmy_mes_prev"): near(), ram("cam_nvmy_mes_prev2"): near(),
            ram("cam_1_level"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
            ram("cam_in_1_dif"): near(), ram("cam_in_2_dif"): near(),
            ram("ctr_cam_req_ad_ext"): b(rng.choice((0, 1, rng.getrandbits(8)))),
            ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
            BLK + 0x582: data + w(s),
            ram("cam_ref_ivvt_in_1_byte_1_"): b(f6d1), ram("cam_ad_ivvt_in_1_byte_1_"): b(rng.getrandbits(8)),
            ram("conf_ad_rst"): b(rng.choice((0, 0, 1))),
            ram("lv_pl"): w(rng.getrandbits(16)), ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~4),
            ram("lv_cam_ad_avl_nvmy_ivvt"): w(rng.getrandbits(16)), ram("lv_dc_rbm"): w(rng.getrandbits(16)),
            "cal": {cal("c_cam_hys_req_ad_ext"): b(rng.getrandbits(6)),
                    cal("c_cam_dif_min_req_ad_ext"): b(rng.getrandbits(6)),
                    cal("c_cam_ref_cor_ivvt_in_1"): w(rng.choice((f6d1 + 0xA0 - 0x8000, f6d1 + 0x460 - 0x8000,
                                                                  rng.getrandbits(16))))}}


TESTS = [Case("Calc_Cam_Dif", inputs, returns=(), runs=5000),
         Case("Set_lv_cam_ad_avl_nvmy_ivvt", inputs, returns=(), runs=500),
         Case("Restore_Cam_Ad_NVM", inputs, returns=(), runs=3000),
         Case("Calc_Cam_Ref_Edges", inputs, returns=(), runs=500)]
