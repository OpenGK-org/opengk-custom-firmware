"""asw/cam/cam_edge.c against the assembly it replaced (cam_edge.a66).

The near functions are called near. p_ivvt_cam_m at the intake cam
structure (0CADAH, see test_ivvt_cam_3) or elsewhere in RAM (0CE00H);
its edge pointer (+8) at 0F6D0H. The edge counter one past cam_1_edge_ctr_prev or
not; the cam position around the tooth windows (set in calibration), the
level and limp-home 0/1; the debounce around 0, 1 and its maximum; the
healing conditions around their limits. The DTC record runs as it is on
random RAM.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "34434be"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    pos_c, neg_c, dyw, rev = rng.getrandbits(7), rng.getrandbits(7), rng.getrandbits(4), rng.getrandbits(4)
    mx = rng.choice((1, 3, rng.getrandbits(8)))
    pos = rng.choice((pos_c, neg_c, pos_c + dyw, neg_c - dyw - 1, 0x78 - pos_c, 0x78 - neg_c,
                      rng.getrandbits(8))) + rng.randint(-1, 1)
    ctr = rng.getrandbits(16)
    pm = rng.choice((0xCADA, 0xCE00))
    v = {ram("p_ivvt_cam_m"): w(pm), pm + 8: w(0xF6D0), pm + 0x13: b(rng.getrandbits(8)),
         ram("cam_1_psn_av"): w((pos & 0xFF) << 4 | rng.getrandbits(4)),
         ram("cam_1_tooth_prev"): b(rng.choice((0x78 - pos_c, 0x78 - neg_c, rng.getrandbits(8))) + rng.randint(-2, 2)),
         ram("cam_1_edge_ctr"): w(ctr), ram("cam_1_edge_ctr_prev"): w(rng.choice((ctr - 1, ctr - 1, ctr, rng.getrandbits(16)))),
         ram("cam_1_level"): b(rng.choice((0, 1))), ram("cam_err_lih"): b(rng.choice((0, 0, 1))),
         ram("abc_cam"): b(rng.choice((0, 1, 2, mx - 1, mx, rng.getrandbits(8)))),
         ram("ctr_seg_cam_lih"): b(rng.choice((0, 0, 1))), ram("ctr_cam_diag_eng_stop"): b(rng.getrandbits(3)),
         ram("n_grd"): b(rng.randint(-20, 20)), ram("n_C93C"): w(rng.getrandbits(16)),
         ram("n_sp_is_max"): w(rng.getrandbits(14)), ram("dtc_test_result"): b(0),
         ram("state_fuel_req"): b(rng.getrandbits(8)),
         "cal": {cal("c_cam_1_edge_tooth_pos"): b(pos_c), cal("c_cam_1_edge_tooth_neg"): b(neg_c),
                 cal("c_cam_dyw_diag"): b(dyw), cal("c_cam_eng_rev"): b(rev), cal("c_abc_max_cam"): b(mx),
                 cal("c_abc_inc_cam"): b(rng.choice((1, 2, rng.getrandbits(8)))),
                 cal("c_n_grd_cam_lih_diag"): b(rng.randint(0, 20)),
                 cal("c_cam_diag_eng_stop_max"): b(rng.getrandbits(3))}}
    for n in ("lv_ecu_stat", "sched_flags2", "lv_cam_err", "lv_crk_tooth_err", "state_out_fault", "state_out_req",
              "state_out_diag"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.8:
        v[ram("lv_ecu_stat")] = w(0x200)
        v[ram("sched_flags2")] = w(0x4000)
        v[ram("lv_cam_err")] = w(int.from_bytes(v[ram("lv_cam_err")], "little") & ~(1 << 5))
        v[ram("lv_crk_tooth_err")] = w(int.from_bytes(v[ram("lv_crk_tooth_err")], "little") & ~0x280)
    return v


TESTS = [Case("Diag_DTC_Cam", inputs, returns=(), runs=10000, near=True),
         Case("Snapshot_Cam_Edge_Ctr", inputs, returns=(), runs=100, near=True),
         Case("Calc_Crank_Tooth_Pattern", inputs, returns=(), runs=5000, near=True),
         Case("Set_Out_FuelReq", inputs, returns=(), runs=200)]
