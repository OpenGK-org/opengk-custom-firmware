"""asw/comm/comm_m01_2.c against the assembly it replaced (comm_m01_2.a66,
by then KWP_App_Read_DataBlock_By_RecordId alone: OBD mode 06).

KWP_App_Read_DataBlock_By_RecordId (far): the request in RAM, its test id
one of the handled ones (each twice as often) or random, the OBD services
on (lv_conf_mis bit 4) in most runs; the codings, the monitors'
availability words and done bytes (bit 5) random or set, p_lam_bank1 at a
record in RAM, the values around their limits (the EVAP leak's against
c_dtp_dif_min_diagcp, the purge valve's against c_diagcp_dia_max); the
calibration as it is but the limits the values meet. The length in RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d28168d"

REQ, REC = 0xE300, 0xE400
IDS = (0x00, 0x20, 0x40, 0x60, 0x80, 0xA0, 0x01, 0x02, 0x21, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x41, 0x42, 0x81,
       0xA1, 0xA2, 0xA3, 0xA4, 0xA5)
DONE = ("dtc_done_m06_o2up", "dtc_done_m06_cat", "dtc_done_m06_o2dn", "dtc_done_m06_misrate", "dtc_done_m06_cp_dtp",
        "dtc_done_m06_cp_dia", "dtc_done_m06_cp_dia2", "dtc_done_m06_cp_cps", "dtc_done_m06_lsh_up",
        "dtc_done_m06_lsh_down", "dtc_done_m06_fsd", "dtc_st_mis_cyl0", "dtc_st_mis_cyl1", "dtc_st_mis_cyl2",
        "dtc_st_mis_cyl3")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    rid = rng.choice(IDS + IDS + (rng.getrandbits(8),))
    v = {"R12": REQ, REQ: bytes([rid]) + bytes(rng.getrandbits(8) for _ in range(3)),
         ram("lv_conf_mis"): w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0x10, 0))),
         ram("conf_lam"): b(rng.choice((0, 1, 1))), ram("conf_cat_eff"): b(rng.choice((0, 1, 1, 2))),
         ram("conf_diagcp"): b(rng.choice((0, 1, 1))),
         ram("p_lam_bank1"): w(REC), REC + 0x100: bytes(rng.getrandbits(8) for _ in range(0xD0)),
         ram("dtc_nrdy_2_"): w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
         ram("dtc_nrdy_1_"): w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
         ram("dtc_nrdy_4_"): w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
         ram("lam_bank_1_ls_up_obd2_struct_vls_cyc_dif_mod_6"): b(rng.getrandbits(8))}
    for n in DONE:
        v[ram(n)] = b(rng.getrandbits(8) | rng.choice((0x20, 0, 0)))
    d = rng.getrandbits(16)
    v[ram("dtp_mv_mod_6_sword")] = w(d)
    v[ram("dtp_dif_cor_mod_6_sword")] = w(rng.getrandbits(16))
    a = rng.getrandbits(8)
    v[ram("diagcp_dia_mod_6")] = b(a)
    v["cal"] = {cal("c_dtp_dif_min_diagcp"): w(rng.choice((d, d + 1, d - 1, rng.getrandbits(16)))),
                cal("c_diagcp_dia_max"): b(rng.choice((a, a + 1, a - 1, rng.getrandbits(8)))),
                cal("c_t_sum_max_max_fsd"): w(rng.getrandbits(16)), cal("c_t_sum_min_max_fsd"): w(rng.getrandbits(16))}
    return v


TESTS = [Case("KWP_App_Read_DataBlock_By_RecordId", inputs, returns=("RL4",), runs=12000)]
