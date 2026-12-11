"""asw/seg/seg_er_2.c against the assembly it replaced (seg_er_2.a66).

Each function (near). Mul_Div_S16: products and divisors near the
quotient's overflow, the divisor 0, 1 or -1 in some runs (DIVL's own
results). Advance_Buffer_2: the segment time buffer, 1-7 words.
Calc_IV_Off_ER: the window's inputs around their limits, all met in half
the runs. Calc_ER_Thd_Adapt_2: the corrections and deviations around the
limit (small maximum), the factor 0 or small. Calc_Mis_Detect_Cond: the
segment time 0, 0FFFFh or random, the air mass step around its map
(constant in some runs), the angle snapshots, the segment 0-4, the spread
counter 0/1, the cold start inputs around their limits, the off counters
0-2, the minimum air mass's conditions all met in half the runs and its
maps constant (with the fade-out's other conditions clear then).
Calc_ER_Av_Seg: the segment 0-7, the buffer random or
close values, the threshold maps constant in some runs around er_av, the
counters on their limits. Diag_IV_Misfire: the misfire bits with the
cylinder bit set or not, igc_diag_mis 0Fh in some runs.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c28dcf3"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def s16(rng):
    return rng.choice((rng.randint(-0x8000, 0x7FFF), rng.randint(-200, 200)))


def muldiv(rng):
    a, bb = s16(rng), s16(rng)
    c = rng.choice((0, 1, -1, 4, rng.randint(-0x8000, 0x7FFF), max(1, abs(a * bb) >> 15)))
    return {"R12": a & 0xFFFF, "R13": bb & 0xFFFF, "R14": c & 0xFFFF}


def advance(rng):
    return {"R12": 0xD056, "R13": rng.randint(1, 7), "R14": rng.getrandbits(16),
            0xD056: bytes(rng.getrandbits(8) for _ in range(16))}


def iv_off(rng):
    c = {}
    n = rng.getrandbits(8)
    c[cal("c_n_seg_t_ad_max_er")] = b(near(rng, n))
    c[cal("c_n_seg_t_ad_min_er")] = b(near(rng, n))
    d = s16(rng)
    c[cal("c_seg_t_ad_cor_drv1_max_er")] = w(rng.choice((abs(d), abs(d) + 1, rng.getrandbits(16))))
    ok = rng.random() < 0.5
    return {ram("lv_iga_dif_max_er"): w(rng.getrandbits(16) & (~0xC if ok else 0xFFFF)),
            ram("lv_pl"): w(rng.getrandbits(16) | (4 if ok else 0)),
            ram("iv_off_er"): b(0x0F if ok or rng.random() < 0.5 else rng.getrandbits(8)),
            ram("n_32"): b(n), ram("drv1_er"): w(d),
            ram("lv_er_carb_b4"): w(rng.getrandbits(16) & (~0x50 if ok else 0xFFFF)),
            ram("t_seg_ad_dly"): b(0 if ok else rng.choice((0, 1, rng.getrandbits(8)))),
            ram("lv_act_diagcps"): w(rng.getrandbits(16)), "cal": c}


def thd2(rng):
    c = {}
    mx = rng.choice((1, 2, 0x10, rng.getrandbits(8)))
    c[cal("c_crk_dif_max_er")] = w(mx)
    c[cal("c_seg_t_ad_crlc_er")] = w(rng.choice((0, 0x8000, 0xFFFF, rng.getrandbits(16))))
    lim = (mx << 6) & 0xFFFF
    v = {ram("lv_act_diagcps"): w(rng.getrandbits(16) | (0x4000 if rng.random() < 0.85 else 0)),
         ram("seg_t_mes"): w(rng.getrandbits(16)), ram("seg_t_mes_er_0_"): w(rng.choice((0x100, 0x8000,
                                                                               rng.getrandbits(16)))),
         0xD068: bytes(rng.getrandbits(8) for _ in range(6)),
         0xF81A: b"".join(w(rng.choice((lim, -lim, lim - 1, s16(rng)))) for _ in range(3)),
         ram("lv_iga_dif_max_er"): w(rng.getrandbits(16)),
         ram("fac_thd_ad_er"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))), "cal": c}
    return v


def detect(rng):
    c = {}
    mx = rng.getrandbits(15)
    if rng.random() < 0.6:
        c[cal("ip_maf_dif_max_er__maf")] = w(mx) * 6
    d = rng.getrandbits(8)
    c[cal("c_iga_dif_max_er")] = b(near(rng, d))
    c[cal("c_iga_dif_cycnr_er")] = b(rng.getrandbits(8))
    dly = rng.getrandbits(16)
    c[cal("c_maf_dif_dly_er")] = w(near(rng, dly, 16))
    ts, t = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_tco_st_min_er")] = b(near(rng, ts))
    c[cal("c_tco_min_er")] = b(near(rng, t))
    ast = rng.getrandbits(16)
    c[cal("c_t_ast_dly_er")] = w(near(rng, ast, 16))
    n32, nz = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_n_min_er")] = b(near(rng, nz))
    c[cal("c_n_max_er")] = b(near(rng, n32))
    mm = rng.getrandbits(16)
    if rng.random() < 0.6:
        for k in ("ip_maf_min_er_at", "ip_maf_min_er_mt"):
            c[cal(k)] = w(mm) * 36
        for k in ("ip_maf_min_add_er_at", "ip_maf_min_add_er_mt"):
            c[cal(k)] = w(rng.choice((0xFFFF, 0, rng.getrandbits(16)))) * 36
    ok = rng.random() < 0.5
    snap = rng.getrandbits(8)
    v = {ram("seg_t_mes"): w(rng.choice((0, 0xFFFF, rng.getrandbits(16)))),
         ram("maf_word"): w(rng.choice((mm, mm - 1, rng.getrandbits(16)))),
         ram("maf_dif"): w(rng.choice((mx, mx + 1, -mx, s16(rng)))),
         ram("mis_maf_dif_dly"): w(rng.choice((0, dly, rng.getrandbits(16)))),
         ram("lv_iga_dif_max_er"): w(rng.getrandbits(16) & (~4 if ok else 0xFFFF)),
         ram("seg_nr"): b(rng.choice((0, 1, 2, 3, 4))),
         0xC3C2: bytes(rng.choice((snap, snap + d, snap - d, rng.getrandbits(8))) & 0xFF for _ in range(4)),
         0xF5A8: bytes(rng.getrandbits(8) for _ in range(8)),
         ram("mis_iga_dif_ctr"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))),
         ram("lv_n_max_isa_err"): w(rng.getrandbits(16)),
         ram("tco_st"): b(ts), ram("tco"): b(t), ram("t_ast"): w(ast),
         ram("mis_er_cfg"): b(rng.getrandbits(8)), ram("mis_er_cyl_bit"): b(rng.choice((1, 2, 4, 8))),
         ram("seg_nr_er"): b(rng.choice((0, 1, 2, 3))),
         0xC3BA: bytes(rng.choice((0, 1, 2)) for _ in range(4)),
         ram("n_32"): b(n32), ram("n_32_z_er"): b(nz),
         ram("mis_segt_inh"): b(0 if ok else rng.choice((0, rng.getrandbits(8)))),
         ram("iv_off_er"): b(rng.getrandbits(8)),
         ram("lv_cam_err"): w(rng.getrandbits(16) & (~0x6C if ok else 0xFFFF)),
         ram("lv_carb_err"): w(rng.getrandbits(16) & (~0x200 if ok else 0xFFFF)),
         ram("lv_ecu_stat"): w((rng.getrandbits(16) | (0x1000 if ok else 0)) & ~0x4000),
         ram("lv_diag_trip_avl_ivvt"): w(rng.getrandbits(16) & (~0x10 if ok else 0xFFFF)),
         ram("lv_er_carb_b4"): w(rng.getrandbits(16) & (~0x100 if ok else 0xFFFF)),
         ram("abs_def"): w(rng.getrandbits(16)), ram("amp"): w(rng.getrandbits(16)),
         ram("lv_act_diagcps"): w(rng.getrandbits(16)), "cal": c}
    if ok:
        # the minimum air mass's path open: no step, spread or cold start
        v[ram("mis_maf_dif_dly")] = w(0)
        v[ram("maf_dif")] = w(0)
        v[ram("mis_iga_dif_ctr")] = b(0)
        v[0xC3C2] = bytes([snap] * 4)
        v[ram("lv_n_max_isa_err")] = w(rng.getrandbits(16) & ~4)
        v[ram("t_ast")] = w(0xFFFF)
        v[ram("tco_st")] = b(0xFF)
        v[ram("n_32_z_er")] = b(0xFF)
        v[ram("n_32")] = b(0)
    return v


def av_seg(rng):
    c = {}
    th = rng.getrandbits(16)
    if rng.random() < 0.5:
        for k in ("ip_thd_er_at", "ip_thd_er_mt"):
            c[cal(k)] = w(th) * 60
    t0 = rng.getrandbits(16)
    buf = b"".join(w(rng.choice((t0, t0 + rng.randint(-50, 50), rng.getrandbits(16)))) for _ in range(8))
    v = {ram("seg_nr_er"): b(rng.choice((0, 1, 2, 3, 4, 7))),
         0xF818: bytes(rng.getrandbits(8) for _ in range(16)),
         ram("seg_t_mes"): w(rng.choice((t0, rng.getrandbits(16)))), 0xD056: buf,
         ram("drv2_mmv_er"): w(rng.getrandbits(16)), ram("abs_def"): w(rng.getrandbits(16)),
         ram("n_32"): b(rng.getrandbits(8)),
         ram("lv_act_diagcps"): w(rng.getrandbits(16)),
         ram("lv_iga_dif_max_er"): w(rng.getrandbits(16)),
         ram("mis_crank_seg"): w(rng.getrandbits(16)), ram("mis_maf_in"): w(rng.getrandbits(16)),
         ram("fac_thd_er_tco_ch"): b(rng.choice((0x80, rng.getrandbits(8)))),
         ram("fac_thd_ad_er"): w(rng.choice((0, rng.getrandbits(16)))),
         ram("mis_er_cfg"): b(rng.choice((0x0F, rng.getrandbits(8)))),
         ram("mis_er_cyl_bit"): b(rng.choice((1, 2, 4, 8))),
         ram("mis_state_er"): b(rng.getrandbits(8)),
         ram("mis_nr_tdc_er"): bytes(rng.getrandbits(8) for _ in range(4)),
         0xD088: bytes(rng.getrandbits(8) for _ in range(16)),
         0xD096: b"".join(w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16)))) for _ in range(8)),
         ram("ctr_mis_tot_dc"): w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16)))),
         ram("ctr_mis_tot_nvmy"): rng.choice((b"\xff" * 4, b"\xfe" + b"\xff" * 3, b"\xff\xff\x00\x00",
                                              bytes(rng.getrandbits(8) for _ in range(4)))),
         "cal": c}
    return v


def diag_iv(rng):
    return {ram("mis_er_cyl_bit"): b(rng.choice((1, 2, 4, 8))), ram("mis_state_er"): b(rng.getrandbits(8)),
            ram("igc_diag_mis"): b(rng.choice((0x0F, rng.getrandbits(8)))),
            ram("iv_diag_mis"): b(rng.getrandbits(8)), ram("mis_crank_seg"): w(rng.getrandbits(16)),
            ram("mis_maf_in_byte_1_"): b(rng.getrandbits(8))}


TESTS = [Case("Mul_Div_S16", muldiv, returns=("R4",), near=True, runs=3000),
         Case("RetC_0_ae0", returns=("R4",), near=True, runs=50),
         Case("Advance_Buffer_2", advance, returns=(), near=True, runs=500),
         Case("Calc_IV_Off_ER", iv_off, returns=(), near=True, runs=3000),
         Case("Calc_ER_Thd_Adapt_2", thd2, returns=(), near=True, runs=3000),
         Case("Calc_Mis_Detect_Cond", detect, returns=(), near=True, runs=5000),
         Case("Calc_ER_Av_Seg", av_seg, returns=(), near=True, runs=5000),
         Case("Diag_IV_Misfire", diag_iv, returns=(), near=True, runs=2000)]
