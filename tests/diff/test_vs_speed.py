"""Part of asw/vs/vs_seq.c against vs_seq.a66, which it came from.

EngSpeedLimit_Coord: the condition words random or clear, vs 0 or random,
tco, n_32, the gears and the standstill timer on their limits, the
limits' bytes random or FFh, the speed ratio either side of 7FFh, the
fuel request 0, 4 or random. Calc_VS_RR: p_vs_meas at 0CDECH, its +6
pointing at the ring's write index (0E100H) and +0AH at a ring of 16
32-bit segment times (0E120H), most of them under 0C000H with small
steps, some with a high word; the read index 0-15, vs_rr in and out of
its window, the roughness threshold's curve constant (on the filtered
value in some runs), segment times of BFFEh-C000h; the speed ratio 100h
with the engine speed putting the limit just above 1FE0h. The temperature
curves constant on their limits in some runs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f6cbba9"     # last commit with these in vs_seq.a66

IDX, RING = 0xE100, 0xE120


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x - 1, x, x + 1, rng.getrandbits(bits))) & ((1 << bits) - 1)


def inputs(rng):
    c = {}
    v = {}
    for n in ("lv_cam_err", "lv_lam_lim_1_err", "lv_dur_igc_0_err", "lv_crk_tooth_err", "lv_n_max_isa_err",
              "lv_ct", "abs_def", "lv_ch", "state_out_fault", "state_out_req", "state_out_diag", "obd_sf",
              "lv_conf_mis", "lv_inh_fsd_cp", "dtc_status_work"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.4:
        for n in ("lv_cam_err", "lv_lam_lim_1_err", "lv_dur_igc_0_err"):
            v[ram(n)] = w(rng.choice((0, 1 << rng.randint(0, 15))))
        v[ram("lv_ct")] = w(0)
        v[ram("abs_def")] = w(rng.choice((0, 0x10)))
    vs = rng.choice((0, 0, rng.getrandbits(8)))
    t, n32, gm, ga = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(3), rng.getrandbits(3)
    tm = rng.getrandbits(16)
    c.update({cal("c_tco_n_max_vs_0"): b(near(rng, t)), cal("c_n_max_vs_0"): b(near(rng, n32)),
              cal("c_gr_mt"): b(near(rng, gm)), cal("c_gr_at"): b(near(rng, ga)),
              cal("c_t_n_max_vs_0"): w(near(rng, tm, 16)), cal("c_n_max_thd_min"): b(rng.getrandbits(8))})
    for k in ("c_n_max_gr", "c_n_max_vs_err", "c_n_max_tps_maf_err", "c_n_max_isa_err", "c_n_max_crk_lih",
              "c_n_max_mt", "c_n_max_at", "c_n_max_mt_dt", "c_n_max_at_dt"):
        c[cal(k)] = b(rng.choice((0xFF, rng.getrandbits(8))))
    vr = rng.getrandbits(8)
    lo, hi = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_vs_min_rr")] = b(rng.choice((vr, vr - 1, lo)))
    c[cal("c_vs_max_rr")] = b(rng.choice((vr, vr + 1, hi, 0xFF)))
    c[cal("ip_wheel_grd_mmv_thd__vs_rr")] = w(rng.getrandbits(rng.choice((4, 8, 16)))) * 8
    v.update({ram("vs"): b(vs), ram("tco"): b(t), ram("n_32"): b(n32), ram("gr_mt"): b(gm), ram("gr_at"): b(ga),
              ram("t_n_max_vs_0"): w(tm), ram("vs_max"): b(rng.getrandbits(8)),
              ram("n_C93C"): w(rng.getrandbits(16)), ram("pat_inh_iv"): b(rng.choice((8, 8, 0, rng.getrandbits(8)))),
              ram("tmr_efp_vs"): w(rng.choice((0, 1, rng.getrandbits(16)))),
              ram("state_fuel_req"): b(rng.choice((0, 4, 5, rng.getrandbits(8)))),
              ram("crk_lih_act"): b(rng.choice((0, 1))),
              ram("dtc_rec_isa_1"): b(rng.getrandbits(8)), ram("dtc_rec_isa_2"): b(rng.getrandbits(8)),
              ram("state_th_diag"): w(rng.choice((0, 1, rng.getrandbits(16)))),
              ram("t_dly_er_rr"): w(rng.choice((0, 1, rng.getrandbits(16))))})
    # the rear wheel's segment ring
    v[ram("p_vs_meas")] = w(0xCDEC)
    v[0xCDEC + 6] = w(IDX)
    v[0xCDEC + 0x0A] = w(RING)
    ring = bytearray()
    base = rng.randint(0x1000, 0xB000)
    for _ in range(16):
        r = rng.random()
        x = (base + rng.randint(-0x400, 0x400) if r < 0.75 else
             rng.choice((0xBFFE, 0xBFFF, 0xC000)) if r < 0.9 else rng.getrandbits(17))
        ring += (x & 0xFFFFFFFF).to_bytes(4, "little")
    v[RING] = bytes(ring)
    rd = rng.getrandbits(4)
    v[ram("idx_vs_rr")] = b(rd)
    v[IDX] = b(rng.choice(((rd + rng.randint(0, 4)) & 15, rd, rng.getrandbits(4))))
    if rng.random() < 0.5:
        # inside the window
        v[ram("vs")] = b(vr)
        v[ram("lv_cam_err")] = w(int.from_bytes(v[ram("lv_cam_err")], "little") & ~0x180)
        c[cal("c_vs_min_rr")] = b(min(lo, vr - 1) if vr else 0)
        c[cal("c_vs_max_rr")] = b(0xFF)
    if rng.random() < 0.2:
        # the roughness value on its threshold (the filter held: constant 0)
        k = rng.getrandbits(16)
        v[ram("wheel_grd_mmv")] = w(k)
        c[cal("ip_wheel_grd_mmv_thd__vs_rr")] = w(rng.choice((k, k - 1))) * 8
        c[cal("c_wheel_grd_crlc_rr")] = w(0)
    if rng.random() < 0.1:
        # the speed ratio 100h (vs_max / vs = 1/8): n_max_vs_max just above 1FE0h
        v[ram("vs")] = b(8)
        v[ram("vs_max")] = b(1)
        v[ram("n_C93C")] = w(rng.randint(0xFEF0, 0xFFA0))
    if rng.random() < 0.3:
        # the temperature curves constant, on the range limits
        tl = rng.getrandbits(8)
        c[cal("c_tia_max_diag")] = b(tl)
        c[cal("c_tia_min_diag")] = b(rng.getrandbits(8))
        c[cal("ip_tia__vtia")] = bytes([(tl + rng.choice((0, 1))) & 0xFF] * 16)
        tc = rng.getrandbits(8)
        c[cal("c_tco_diag")] = b(rng.choice((tc, tc + 1)))
        c[cal("c_tco_max_diag")] = b(0xFF)
        c[cal("c_tco_min_diag")] = b(0)
        c[cal("ip_tco__vtco")] = bytes([tc] * 32)
    v["cal"] = c
    return v


TESTS = [Case("Reset_n_max_thd_49e", inputs, returns=(), runs=100),
         Case("EngSpeedLimit_Coord", inputs, returns=(), runs=6000),
         Case("Set_Out_FuelReq_2", inputs, returns=(), runs=300),
         Case("Calc_VS_RR", inputs, returns=(), runs=6000),
         Case("Acq_TIA_TCO_Inputs", inputs, returns=(), runs=2000),
         Case("Calc_TIA_TCO_Plaus", inputs, returns=(), runs=1000)]
