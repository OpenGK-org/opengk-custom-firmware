"""asw/osc.c against the assembly it replaced (osc.a66).

OBD_Set_SysFlags walks the fault memory list (0C3DBH, fmy_f_anz 0-5
entries, indices below 60h: the DTC table has 66h) through the DTC
records (0D0D0H, 14 bytes each) and the table's status pointers; the flag
words random. The event queue indices 0-31 around each other (full or
not). Calc_Drv0_Er_Osc: drv0_er's sign the same as last time or not, the
segment 0-3 (or random: the shift keeps 4 bits), speed and ratio around
their limits, the counters 0, 1 or random. The roughness adaptation runs
Calc_ER_Adapt_Precond and Check_ER_Adapt_State as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "2db065a"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    nmax, ratio = rng.getrandbits(8), rng.getrandbits(8)
    wr = rng.getrandbits(5)
    er = rng.getrandbits(32)
    last_hi = rng.choice(((er >> 16) ^ 0x8000, er >> 16, rng.getrandbits(16)))
    v = {ram("fmy_f_anz"): b(rng.randrange(6)),
         0xC3DB: bytes(rng.randrange(0x60) for _ in range(5)),
         ram("tq_lo_wr"): b(wr), ram("tq_lo_rd"): b(rng.choice(((wr + 1) & 31, wr, rng.getrandbits(5)))),
         ram("seg_nr_er"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
         ram("iv_off_er"): b(rng.getrandbits(8)), ram("mis_state_er"): b(rng.getrandbits(8)),
         ram("crk_mis_seg_max_osc"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("n_32"): b(rng.choice((nmax, nmax - 1, rng.getrandbits(8)))),
         ram("crk_vs_n_ratio_osc"): b(rng.choice((ratio, ratio + 1, rng.getrandbits(8)))),
         ram("drv0_er"): w(er), ram("er_drv0_carry"): w(er >> 16), ram("er_drv0_carry_prev"): w(last_hi),
         ram("crk_seg_sum_frq_osc"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("ctr_crk_seg_act_osc"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("maf_word"): w(rng.getrandbits(16)),
         "cal": {cal("c_crk_n_max_osc"): b(nmax), cal("c_crk_vs_n_ratio_osc"): b(ratio)}}
    for n in ("lv_carb_err", "obd_sf", "lv_conf_mis", "lv_ecu_stat", "lv_cdn_diag_maf_dif_ch_int", "lv_er_carb_b4",
              "state_out_fault", "state_out_req", "state_out_diag", "lv_cam_err", "lv_lam_fd2c", "lv_ch"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little")
                                                 & ~(1 << 11))
    return v


TESTS = [Case("OBD_Set_SysFlags", inputs, returns=(), runs=5000),
         Case("Queue_OBD_Set_SysFlags", inputs, returns=(), runs=500),
         Case("Calc_Drv0_Er_Osc", inputs, returns=(), runs=6000),
         Case("Calc_ER_Adapt_Mem", inputs, returns=(), runs=2000),
         Case("Calc_ER_Adapt_State", inputs, returns=(), runs=2000),
         Case("Queue_ER_Adapt_Mem", inputs, returns=(), runs=500),
         Case("ClrBits_lv_carb_err_0ba", inputs, returns=(), runs=50)]
