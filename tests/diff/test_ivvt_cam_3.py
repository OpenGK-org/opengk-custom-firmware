"""asw/ivvt/ivvt_cam_3.c against the assembly it replaced (ivvt_cam_3.a66).

The IVVT workers run as they are on random RAM, with the inhibit byte 0
or 1, state_ivvt 0-4 or random, the event ring indexes random (full and
not), R6 random (IVVT_OCV_Meas_1 reads its caller's RL6), and the usual
bounds: lv_ecu_stat 0, the cp ring index 0-15, the freeze-frame count 0-5,
crc_status 0 (see test_sw_pump_2, test_hi_req). p_ivvt_cam_m/_s hold the
intake cam structures (0CADAH, 0CBCAH), as the firmware keeps them: some
workers run before a group sets them, and a random pointer can read
region-A code that moves between images.

IVVT_MesStep_Start isn't run: on random RAM a callee runs the bootloader's
calculate_crc16_checksum over a long range (the assembly too). It is the
inhibit test, nine calls and the lc_ switch; its calls and their R12
arguments were compared with the assembly's in order (identical,
2026-12-02).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "52829bf"     # last commit with the assembly version


def inputs(rng):
    w = rng.randrange(32)
    v = {ram("ivvt_in_1_struct_ivvt_lv_inh_ivvt"): bytes([rng.choice((0, 0, 1))]),
         ram("state_ivvt"): rng.choice((0, 1, 2, 3, 4, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("tq_mid_wr"): bytes([w]),
         ram("tq_mid_rd"): bytes([rng.choice(((w + 1) & 31, rng.randrange(32)))]),
         ram("p_ivvt_cam_m"): (0xCADA).to_bytes(2, "little"),
         ram("p_ivvt_cam_s"): (0xCBCA).to_bytes(2, "little"),
         ram("ctr_rev_clc_ivvt"): bytes([rng.choice((0, 1, 0xFF, rng.getrandbits(8)))]),
         ram("lv_ecu_stat"): 0, ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]),
         ram("fmy_f_anz"): bytes([rng.randrange(6)]), ram("crc_status"): 0}
    if rng.random() < 0.4:
        v["cal"] = {cal("lc_ena_dly_mes_clc_ivvt"): bytes([rng.choice((0, 1))])}
    return v


TESTS = [Case(f, inputs, returns=(), runs=r, max_instructions=1_000_000) for f, r in
         (("IVVT_Task_Group_1", 500), ("IVVT_CamSp_Group", 300), ("IVVT_Reset_CamSp", 300),
          ("IVVT_Save_CamDif", 300), ("IVVT_Task_Group_2", 300), ("IVVT_MesStep_Tick", 300),
          ("IVVT_Diag_Group", 500), ("IVVT_Rev_Clc_Tick", 1000))]
