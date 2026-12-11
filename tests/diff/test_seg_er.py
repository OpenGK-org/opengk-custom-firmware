"""asw/seg/seg_er.c against the assembly it replaced (seg_er.a66).

The segment index (seg_nr_prev) is 0-3; the misfire chain runs as it is on
random RAM, with lv_ecu_stat 0, the cp ring index 0-15, the freeze-frame
count 0-5 and crc_status 0 (see test_sw_pump_2, test_hi_req). The delays
sit near the calibrated ones, the counters random. seg_nr is a cylinder
segment (0-3): Calc_Mis_Detect_Cond (seg_er_2.a66) stores at
0C3C2H + seg_nr, and a random one reached the freeze-frame list
(0C3DBH), whose index then read past the DTC table into code pointers
that differ between images.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "bda0256"     # last commit with the assembly version


def inputs(rng):
    v = {ram("seg_nr_prev"): bytes([rng.randrange(4)]), ram("seg_nr"): bytes([rng.randrange(4)]),
         ram("mis_segt_inh"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         ram("t_seg_ad_dly"): bytes([rng.choice((0, 1, rng.getrandbits(8)))]),
         ram("mis_maf_dif_dly"): rng.choice((0, 1, 5, rng.getrandbits(16))).to_bytes(2, "little"),
         ram("lv_ecu_stat"): 0, ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]),
         ram("fmy_f_anz"): bytes([rng.randrange(6)]), ram("crc_status"): 0}
    for n in ("lv_iga_dif_max_er", "state_out_fault", "abs_def", "lv_act_diagcps"):
        v[ram(n)] = rng.getrandbits(16).to_bytes(2, "little")
    c = {}
    for n in ("c_tps_grd_dly_er", "c_accout_dly_er", "c_crk_dif_max_er"):
        if rng.random() < 0.4:
            c[cal(n)] = rng.choice((0, 1, 5, 0x1000, 0xFFFF, rng.getrandbits(16))).to_bytes(2, "little")
    if c:
        v["cal"] = c
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Calc_ER_Thd_Adapt", 100), ("Calc_ER_Seg_Ad", 200), ("Calc_ER_Seg_Nr", 2000),
          ("Lookup_Fac_Thd_Er_Tco_Ch", 1000), ("Calc_Mis_FadeOut_TPS", 4000), ("Dec_T_Seg_Ad_Dly", 100),
          ("Calc_Mis_Ctr_Voltage", 1000))]
