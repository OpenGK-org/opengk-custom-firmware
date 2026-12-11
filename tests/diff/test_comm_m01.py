"""asw/comm/comm_m01.c against the assembly it replaced (comm_m01.a66,
bank/bank_o2.a66, conf/conf_m01.a66 and the mode 01 PIDs of
comm_m01_2.a66).

KWP_OBD_Svc01_ReadPID (far): the request in RAM, its PID 00H-4EH (each
handled one more often) or random; the length in RL4, the answer in RAM.
The codings (lv_conf_mis, conf_lam/cp/diagcp) and flags random; the
fault memory's ids within the calibrated DTCs (0-65H: the descriptors
after them are code tables that differ between the images) with their
records' bit 2; the catalyst and O2 groups' descriptors with bit 4
cleared in some runs (the calibration sets it); the groups' records, the readiness and done words, the
monitor faults random or 0; the lambda inputs around their limits, the
equivalence ratio around 800H, the timing around 17H, the EVAP pressure
of either sign; the scaling routines as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "940c94c"

REQ = 0xE300
PIDS = (0x00, 0x01, 0x03, 0x04, 0x05, 0x06, 0x07, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x13, 0x14, 0x15,
        0x18, 0x19, 0x1C, 0x1F, 0x20, 0x21, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x3C, 0x3E, 0x40, 0x41, 0x42,
        0x43, 0x44, 0x45, 0x46, 0x4D, 0x4E)
GROUP_IDS = (0x1F, 0x24, 0x47, 0x48, 0x49, 0x4A)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def sparse(rng, bits=16):
    return rng.choice((0, 0, 1 << rng.randrange(bits), rng.getrandbits(bits)))


def inputs(rng):
    pid = rng.choice(PIDS + PIDS + (rng.randint(0, 0x4E), rng.getrandbits(8)))
    v = {"R12": REQ, REQ: bytes([pid]) + bytes(rng.getrandbits(8) for _ in range(5))}
    v[ram("lv_conf_mis")] = w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0x10, 0)))
    for n in ("conf_lam", "conf_cp", "conf_diagcp"):
        v[ram(n)] = b(rng.choice((0, 1, 1, 2)))
    for n in ("obd_sf", "lv_pl", "obd_rdy_cont", "lv_cdn_diag_maf_dif_ch_int", "lv_cam_err", "lv_inh_int_puc_1"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("lv_cps_err", "lv_lam_lim_1_err", "dtc_grp_lam", "dtc_st_grp_cp", "obd_rdy_complete", "obd_rdy_support"):
        v[ram(n)] = w(sparse(rng))
    for n in ("dtc_done_o2_0", "dtc_done_o2_1", "dtc_done_o2_2", "dtc_done_vls_up_puc", "dtc_done_vls_up_stk",
              "dtc_done_vls_down_puc", "dtc_done_o2h_0", "dtc_done_o2h_1", "dtc_done_cp_0", "dtc_done_cp_1",
              "dtc_done_cp_2", "dtc_done_cp_3", "dtc_done_cp_4", "obd_mon_cat_ena", "obd_mon_o2_ena", "obd_ff_ctl"):
        v[ram(n)] = b(rng.getrandbits(8) & ~rng.choice((4, 4, 0)))
    n = rng.randint(0, 5)
    v[ram("fmy_f_anz")] = b(n)
    v[0xC3DB] = bytes(rng.randint(0, 0x65) for _ in range(6))
    if rng.random() < 0.4:
        # the catalyst and O2 groups' descriptors (0A181CH/0A1832H, 12H in the
        # calibration) without bit 4, so PID 01 counts their faults
        v[0xA181C] = b(0x02)
        v[0xA1832] = b(rng.choice((0x02, 0x12)))
    for i in GROUP_IDS:
        v[0xD0DA + 14 * i] = b(rng.getrandbits(8) & ~rng.choice((4, 0)))
    t, a = rng.getrandbits(16), rng.getrandbits(16)
    c = {cal("c_temp_min_ls_up"): w(rng.choice((t, t + 1, rng.getrandbits(16)))),
         cal("c_vls_afr_min_diag"): w(rng.choice((a, a + 1, rng.getrandbits(16)))),
         cal("c_vls_afl_max_diag"): w(rng.choice((a, a - 1, rng.getrandbits(16))))}
    v.update({ram("teg_dyn"): w(t), ram("lam_bank_1_ls_up_vls_up"): w(a),
              ram("lamb_sp"): w(rng.choice((0x7FF, 0x800, 0x801, rng.getrandbits(16)))),
              ram("ign_cc_3"): b(rng.choice((0x16, 0x17, 0x18, rng.getrandbits(8)))),
              ram("dtp_sword"): w(rng.choice((-3, -2, -1, 0, 1, 3, rng.getrandbits(16)))),
              ram("maf_max_cor"): w(rng.getrandbits(16) | 1), "cal": c})
    return v


TESTS = [Case("KWP_OBD_Svc01_ReadPID", inputs, returns=("RL4",), runs=15000)]
