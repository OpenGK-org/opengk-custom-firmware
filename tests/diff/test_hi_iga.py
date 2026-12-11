"""asw/hi/hi_iga.c against the assembly it replaced (hi_iga.a66).

The task bodies run with every routine they call as it is, on random RAM
kept where the firmware keeps it: idx_cp_prs_ring 0-15 and fmy_f_anz 0-5
(see test_sw_pump_2), seg_nr 0-3, the injection states even 0-18 (see
test_ti_hom), the timers stopped, conf_vs 0-2 (above 2, Calc_VS_ConfLearn
reads both speed sensors) and its structure (p_vs_meas, 0CDECH) with its
pointers into RAM (+6, +8 the capture bytes, +0AH a 16-word ring; random,
Acq_VehicleSpeed writes anywhere). The rings' indices 0-1FH, equal or next
to each other (a full ring); the counters (lv_iga_f4c8, ctr_task_tq_conv, t_cpu_load_max_dly,
cycnr_hys_pu, t_pl_diagcp) on 0, 1 or random; the flags random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "68ad221"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def ring(rng, wr, rd):
    i = rng.randrange(32)
    return {ram(wr): b(i), ram(rd): b(rng.choice((i, (i + 1) & 0x1F, rng.randrange(32))))}


def inputs(rng):
    v = {ram("idx_cp_prs_ring"): b(rng.randrange(16)), ram("fmy_f_anz"): b(rng.randrange(6)),
         ram("seg_nr"): b(rng.randrange(4)),
         ram("idx_knk_load_zone"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("lv_iga_f4c8"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("ctr_task_tq_conv"): b(rng.getrandbits(8)), ram("t_cpu_load_max_dly"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("cycnr_hys_pu"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
         ram("t_pl_diagcp"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("cp_state"): w(rng.choice((4, 5, rng.getrandbits(16)))),
         ram("conf_vs"): b(rng.choice((0, 1, 2))),
         ram("dbc_rly_efp"): b(rng.choice((2, 3, rng.getrandbits(8)))),
         ram("cpu_load"): w(rng.getrandbits(16)), ram("cpu_load_max_word"): w(rng.getrandbits(16)),
         ram("crc_status"): w(rng.choice((0, rng.getrandbits(16)))),
         ram("p_vs_meas"): w(0xCDEC),
         0xCDEC + 6: w(0xE100) + w(0xE102) + w(0xE110),
         0xE100: bytes((rng.randrange(16), 0, rng.randrange(16), 0)),
         0xFF50: w(0), "T0": rng.getrandbits(16), "T1": rng.getrandbits(16)}
    v.update(ring(rng, "tq_hi_wr", "tq_hi_rd"))
    v.update(ring(rng, "tq_mid_wr", "tq_mid_rd"))
    for n in ("inj_ic_cyl0", "inj_ic_cyl1", "inj_ic_cyl2", "inj_ic_cyl3"):
        v[ram(n)] = b(2 * rng.randrange(10))
    return v


TESTS = [Case(f, inputs, returns=(), runs=r) for f, r in
         (("Build_DAQ_SignalList", 2000), ("Calc_CDN_Diag_MAF_Cond", 500), ("Set_lv_iga_dif_max_er", 500),
          ("Set_lv_iga_dif_max_er_d62d", 500), ("Set_lv_iga_dif_max_er_d62f", 500), ("Calc_CPU_Load", 500),
          ("Task_TqConverter", 500), ("Task_COP_IGA_TI", 300), ("Task_TI_Reset", 200), ("Task_Idle_Gear", 300),
          ("Task_TQI_Coord", 300), ("Task_TQ_Control", 300), ("Task_AirPath_ISA", 300),
          ("Task_SpeedLimit_Loss", 300))]
