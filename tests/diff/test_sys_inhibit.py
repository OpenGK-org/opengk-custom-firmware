"""asw/sys/sys_inhibit.c against the assembly it replaced (sys_inhibit.a66).

Each function (far). The inhibits: the codings (conf_lam 0 or not,
conf_cat_eff 1 or not, conf_cp 0 or not), each fault word 0, one bit,
two bits or random, lv_ecu_stat bits 9/11/12, the O2 monitors' done bytes
with bit 4 or not, the inhibit words themselves random (bits 12/13 are
the code's scratch). NVM_Restore_s5dc: the NVM block (nvm_blk_off/f892) in
RAM (page 3, 0D400H), 50H bytes at 5DCH and at 62CH mostly their
xor_routine sum (see test_mem_cppwm), lv_ecu_stat bit 2 set in some runs.
Set_Cat_Diag_Inh: the fault bits and the calibration's lc_inh_dc_rbm.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "65188db"

BLK = 0xD400

FAULTS = ("lv_cam_err", "lv_cps_err", "lv_lam_lim_1_err", "lv_dur_igc_0_err", "lv_er_carb_b4",
          "lv_conf_mis", "lv_cp_set_close", "lv_acp_err", "lv_can_bus_off_err", "lv_diag_trip_avl_ivvt",
          "lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_amp_ad_rst", "lv_err_maf_tps_ratio_2")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sparse(rng):
    return rng.choice((0, 0, 0, 1 << rng.randint(0, 15), (1 << rng.randint(0, 15)) | (1 << rng.randint(0, 15)),
                       rng.getrandbits(16)))


def inputs(rng):
    v = {ram(n): w(sparse(rng)) for n in FAULTS}
    v[ram("conf_lam")] = b(rng.choice((0, 1, 1, 1, rng.getrandbits(8))))
    v[ram("conf_cat_eff")] = b(rng.choice((1, 1, 0, 2)))
    v[ram("conf_cp")] = b(rng.choice((0, 1, 1)))
    v[ram("lv_ecu_stat")] = w(rng.getrandbits(16))
    for n in ("dtc_done_o2h_0", "dtc_done_o2_0", "dtc_done_o2_1", "dtc_done_o2_2", "dtc_done_p1134"):
        v[ram(n)] = b(rng.getrandbits(8) & ~rng.choice((0x10, 0x10, 0)))
    v[ram("lv_cat_diag_inh_1")] = w(rng.getrandbits(16))
    v[ram("lv_inh_int_puc_1")] = w(rng.getrandbits(16))
    return v


def nvm(rng):
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~rng.choice((4, 4, 0))),
         ram("lv_cat_diag_inh_1"): w(rng.getrandbits(16))}
    data = bytes(rng.getrandbits(8) for _ in range(0x50))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x5DC] = data + s.to_bytes(2, "little")
    return v


def setinh(rng):
    v = inputs(rng)
    v["cal"] = {cal("lc_inh_dc_rbm"): b(rng.choice((0, 0, 0, 1, rng.getrandbits(8))))}
    return v


TESTS = [Case("Calc_Cat_Diag_Inhibit", inputs, returns=(), runs=1000),
         Case("Calc_Cat_Diag_Inhibit_2", inputs, returns=(), runs=12000),
         Case("NVM_Restore_s5dc", nvm, returns=(), runs=2000),
         Case("Set_Cat_Diag_Inh", setinh, returns=(), runs=2000)]
