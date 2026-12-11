"""asw/comm/comm_ret.c against the assembly it replaced (comm_ret.a66).

Diag_CAN_BusOff: the flag words and P6 random (the relay's pin 6 compared
afterwards), pwl_dly_ctr 0-2 or random, the delay and test counters 0, 1
or random, the threshold counter, the battery and ignition voltages
around their calibrated limits; the DTC record runs as it is on RAM.
Diag_Lam_Lim_d1cc: the fault words sparse (most runs none of the
inhibiting faults), state_th_diag 1 mostly, the coolant temperature
random, the two minimum tables (equal as calibrated) random.
The rest: their flag words random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d6205e2"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sparse(rng, bits=16):
    return rng.choice((0, 0, 0, 1 << rng.randrange(bits), rng.getrandbits(bits)))


def common(rng):
    return {ram("fmy_f_anz"): b(rng.randrange(6)), ram("dtc_test_result"): b(rng.choice((0, 0, rng.getrandbits(8)))),
            ram("dtc_status_work"): w(rng.getrandbits(16))}


def bus_off(rng):
    vb, vi, thd = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)
    v = common(rng)
    v.update({"P6": rng.getrandbits(16),
              ram("pwl_dly_ctr"): b(rng.choice((0, 0, 1, 1, 2, rng.getrandbits(8)))),
              ram("rly_bo_dly"): b(rng.choice((0, 0, 0, 0, 1, rng.getrandbits(8)))),
              ram("rly_bo_test"): b(rng.choice((0, 0, 0, 0, 1, rng.getrandbits(8)))),
              ram("rly_bo_thd"): b(rng.choice((thd, thd - 1, thd + 1, rng.getrandbits(8)))),
              ram("vb"): b(rng.choice((vb, vb - 1, vb + 1, rng.getrandbits(8)))),
              ram("v_igk"): b(rng.choice((vi, vi - 1, vi + 1, rng.getrandbits(8)))),
              ram("dtc_rec_p0560"): b(rng.getrandbits(8)), ram("dtc_done_p0560"): b(rng.getrandbits(8)),
              "cal": {cal("c_vb_rly_main_diag"): b(vb), cal("c_v_igk_rly_main_diag"): b(vi),
                      cal("c_t_thd_rly_main_diag"): b(thd),
                      cal("c_t_rly_main_diag"): b(rng.getrandbits(8)),
                      cal("c_t_dly_rly_main_diag"): b(rng.getrandbits(8))}})
    for n in ("lv_ecu_stat", "lv_iga_dif_max_er", "lv_im_p6_p4", "state_out_req", "lv_er_carb_b4", "dtc_rly_cond1",
              "dtc_rly_cond2", "lv_can_bus_off_err", "dtc_ncpl_5_"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


def lam_lim(rng):
    v = common(rng)
    for n in ("lv_cam_err", "lv_dur_igc_0_err", "lv_lam_lim_1_err"):
        v[ram(n)] = w(sparse(rng))
    v[ram("lv_er_carb_b4")] = w(rng.getrandbits(16) & ~rng.choice((0x10, 0x10, 0)))
    for n in ("lv_err_pres_mwss", "lv_cdn_diag_maf_dif_ch_int", "dtc_nena_1_", "dtc_ncpl_1_"):
        v[ram(n)] = w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0)))
    v.update({ram("state_th_diag"): w(rng.choice((1, 1, 1, 0, 2, rng.getrandbits(16)))),
              ram("tco_st"): b(rng.getrandbits(8)), ram("tco_mes"): b(rng.getrandbits(8)),
              ram("dtc_done_p0128"): b(rng.getrandbits(8)),
              # the two minimum tables (equal as calibrated) drawn apart
              "cal": {cal("ip_tco_lam_min__tco_st"): bytes(rng.getrandbits(8) for _ in range(6)),
                      cal("ip_tco_lam_min_is__tco_st"): bytes(rng.getrandbits(8) for _ in range(6))}})
    return v


def flags(rng):
    return {ram("lv_ch"): w(rng.getrandbits(16)), ram("bl_selftest"): w(rng.getrandbits(16))}


TESTS = [Case("Diag_CAN_BusOff", bus_off, returns=("P6",), runs=10000),
         Case("Reset_Rly_Main_Diag", bus_off, returns=(), runs=300),
         Case("Diag_Lam_Lim_d1cc", lam_lim, returns=(), runs=8000),
         Case("CCP_Seed", flags, returns=("R4", "R5"), runs=100),
         Case("CCP_Key_Ok_Cal", flags, returns=("R4",), runs=500),
         Case("CCP_Key_Ok_Daq", flags, returns=("R4",), runs=20),
         Case("CCP_Key_Ok_Pgm", flags, returns=("R4",), runs=20),
         Case("CCP_Cal_Page_Ok", flags, returns=("R4",), runs=20),
         Case("Set_ADDRSEL2_15a", flags, returns=("ADDRSEL2",), runs=20)]
