"""asw/cur.c against the assembly it replaced (cur.a66).

The bank structure at 0C74CH (p_lam_bank1 pointing at it in most runs):
the diagnosis states 0, 1, 2 or random, the timers 0, 1 or random, the
time counter 0, 1, C6h-C9h (the filter's 63h with a constant of 80h),
FFFEh, FFFFh; the signal around its lean and rich thresholds, the
envelope's upper value above its lower one in most runs; the gradient 0,
1 or -1 on thresholds of 0 (an envelope one wide). Targeted runs put the
signal (x64) on the range test's bounds and the amplitude on its limit,
and the temperature and airflow gates on theirs. The entry conditions
met in most runs; R8/R9 (the caller's, used with lv_cam_ad_di_ivvt bit 9)
and the current-on/-off voltages equal or not, either above. The
current-on time 0, 1 or random, the validity inhibition 0 or 1. R6-R9
are compared after the call.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "405b259"     # last commit with the assembly version

BANK = 0xC74C


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pick(rng, *xs):
    return rng.choice(xs + (rng.getrandbits(16),))


def inputs(rng):
    s = bytearray(rng.getrandbits(8) for _ in range(0x108))

    def put(k, x):
        s[k:k + 2] = w(x)

    for sig, lo, hi, mx, mn, stt, tmr, ctr, res, resp in (
            (0x6A, 0x72, 0x74, 0x76, 0x78, 0xC0, 0x102, 0xCC, 0xC8, 0xCA),
            (0x96, 0x9A, 0x9C, 0x9E, 0xA0, 0xE0, 0x104, 0xEE, 0xEA, 0xEC)):
        v_lo = rng.getrandbits(10)
        v_hi = v_lo + rng.randint(0, 200)
        put(lo, v_lo)
        put(hi, v_hi)
        put(sig, rng.choice((v_lo - 1, v_lo, v_hi, v_hi + 1, rng.getrandbits(10))))
        m = rng.getrandbits(15)
        put(mn, m)
        put(mx, m + rng.choice((1, rng.getrandbits(12), 0)) if rng.random() < 0.9 else rng.getrandbits(16))
        put(stt, rng.choice((0, 0, 1, 2, 2, 3, rng.getrandbits(16))))
        put(tmr, pick(rng, 0, 0, 1))
        put(ctr, pick(rng, 0, 1, 0xFFFE, 0xFFFF, rng.randint(0xC6, 0xC9), rng.randint(0, 600)))
        put(res, rng.getrandbits(16))
        put(resp, rng.choice((0, rng.getrandbits(16))))
        if rng.random() < 0.3:
            # the signal inside the lower envelope's range
            put(sig, (m >> 6) + rng.randint(-2, 2))
    for grd, gmin, absv in ((0x7C, 0x7E, 0x80), (0xA4, 0xA6, 0xA8)):
        # the gradient on thresholds of 0 (an envelope 1 wide), the amplitude small
        put(grd, pick(rng, 0, 1, 0xFFFF))
        put(gmin, pick(rng, 0, 0, 0xFFFF))
        put(absv, pick(rng, 0, 1, 2))
    put(0x70, pick(rng, 0, 5, 50))
    put(0x106, rng.choice((4, 4, 4, 3, rng.getrandbits(16))))
    v = {BANK: bytes(s),
         ram("p_lam_bank1"): w(BANK if rng.random() < 0.95 else BANK + 2 * rng.randint(-8, 8)),
         ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & ~(0x800 if rng.random() < 0.9 else 0)),
         ram("lv_pl"): w(rng.getrandbits(16) & ~4 | (0x200 if rng.random() < 0.9 else 0)),
         ram("lv_inh_int_puc_1"): w(rng.getrandbits(16) & ~(0x180 if rng.random() < 0.9 else 0)),
         ram("ls_down_cur_carrier"): w(rng.getrandbits(16) | (4 if rng.random() < 0.9 else 0)),
         ram("state_lam_ctl2"): w(rng.getrandbits(16)),
         ram("lv_cam_ad_di_ivvt"): w(rng.getrandbits(16)),
         ram("lv_lam_lim_1_err"): w(rng.getrandbits(16)),
         ram("lv_err_com_resp_imob"): w(rng.getrandbits(16) & ~(0x60 if rng.random() < 0.7 else 0)),
         ram("maf_kgh"): w(rng.getrandbits(10)),
         ram("teg_dyn"): w(rng.getrandbits(16)), ram("temp_cat_word"): w(rng.getrandbits(16)),
         ram("lsh_up_bank_1_state_lsh_up"): w(rng.choice((4, 4, 4, 3))),
         "R8": rng.getrandbits(16)}
    v["R9"] = rng.choice((v["R8"], rng.getrandbits(16), v["R8"] - rng.getrandbits(8)))
    for on, off in (("vls_cur_on_vls_up_1", "vls_cur_off_vls_up_1"),
                    ("vls_cur_on_vls_down_1", "vls_cur_off_vls_down_1")):
        x = rng.getrandbits(10)
        v[ram(on)] = w(x)
        v[ram(off)] = w(rng.choice((x, x - rng.getrandbits(8), rng.getrandbits(10))))
    for n in ("t_cur_on_ls_up", "t_cur_dly_ls_up", "t_cur_on_ls_down", "t_cur_dly_ls_down", "state_cur_ls_up", "state_cur_ls_down"):
        v[ram(n)] = b(rng.getrandbits(8))
    c = {}
    for side in ("up", "down"):
        c[cal("c_maf_kgh_r_%s_ls" % side)] = w(rng.choice((0x400, rng.getrandbits(10))))
        c[cal("c_t_cur_on_ls_%s" % side)] = b(rng.choice((0, 1, rng.getrandbits(8))))
        c[cal("lc_inh_r_%s_ls_vld" % side)] = b(rng.choice((0, 0, 1)))
        c[cal("c_crlc_ttip_fall_r_%s_ls" % side)] = b(rng.choice((0x80, rng.getrandbits(8))))
        c[cal("c_crlc_ttip_rise_r_%s_ls" % side)] = b(rng.choice((0x80, rng.getrandbits(8))))
        c[cal("c_ctr_vls_afl_cyc_r_%s_ls" % side)] = w(rng.choice((5, 50, rng.getrandbits(16))))
        c[cal("c_fac_err_neg_r_%s_ls" % side)] = b(rng.getrandbits(8))
        c[cal("c_fac_err_pos_r_%s_ls" % side)] = b(rng.getrandbits(8))
        if rng.random() < 0.3:
            # the range test wide open, the thresholds low: the gradient checks
            c[cal("c_vls_mmv_min_rng_tol_ls_%s" % side)] = w(0xFFFF)
            c[cal("c_vls_mmv_min_rng_bol_ls_%s" % side)] = w(0xFFFF)
            c[cal("c_fac_drv1_vls_%s_mmv_min" % side)] = b(rng.choice((0, 1)))
            c[cal("c_drv1_vls_%s_abs_max" % side)] = w(rng.getrandbits(16))
    c[cal("c_temp_cur_on_ls_up")] = w(rng.getrandbits(16))
    c[cal("c_temp_cur_on_ls_down")] = w(rng.getrandbits(16))
    v["cal"] = c
    for name, lim in (("teg_dyn", "c_temp_cur_on_ls_up"), ("temp_cat_word", "c_temp_cur_on_ls_down"),
                      ("maf_kgh", "c_maf_kgh_r_up_ls"), ("maf_kgh", "c_maf_kgh_r_down_ls")):
        if rng.random() < 0.25:
            # on the gate's limit
            t = rng.getrandbits(10)
            c[cal(lim)] = w(t)
            v[ram(name)] = w(t + rng.choice((-1, 0, 1)))
    if rng.random() < 0.3:
        # state 0 at the range test, the signal (x64) on one of its bounds:
        # the lower envelope plus the tolerance or minus the other one
        s = bytearray(v[BANK])
        fd68 = int.from_bytes(v[ram("ls_down_cur_carrier")], "little")
        for side, sig, lo, hi, mx, mn, stt, grd, gmin, absv, bit in (
                ("up", 0x6A, 0x72, 0x74, 0x76, 0x78, 0xC0, 0x7C, 0x7E, 0x80, 6),
                ("down", 0x96, 0x9A, 0x9C, 0x9E, 0xA0, 0xE0, 0xA4, 0xA6, 0xA8, 11)):
            x10 = rng.randint(0x10, 0x3E0)
            x = x10 << 6
            t, bo, d = rng.randint(0, 0x300), rng.randint(0, 0x300), rng.choice((-1, 0, 1))
            mine = x - t + d if rng.random() < 0.5 else x + bo + d
            for k, val in ((sig, x10), (lo, x10 + rng.randint(1, 20)), (hi, x10 + rng.randint(20, 40)),
                           (mn, mine), (mx, mine + 1), (stt, 0), (grd, rng.choice((0, 1))), (gmin, 0)):
                s[k:k + 2] = w(val)
            fd68 &= ~(1 << (bit + 1) | 1 << (bit + 3))  # the idle and check bits
            c[cal("c_vls_mmv_min_rng_tol_ls_%s" % side)] = w(t)
            c[cal("c_vls_mmv_min_rng_bol_ls_%s" % side)] = w(bo)
            c[cal("c_fac_drv1_vls_%s_mmv_min" % side)] = b(0)
            # the amplitude on its limit (the factor 10h: no map)
            k = rng.getrandbits(15)
            c[cal("c_ctr_vls_afl_cyc_r_%s_ls" % side)] = w(0xFFFF)
            c[cal("c_drv1_vls_%s_abs_max" % side)] = w(k)
            s[absv:absv + 2] = w(k + rng.choice((-1, 0, 1)))
        v[BANK] = bytes(s)
        v[ram("ls_down_cur_carrier")] = w(fd68 & ~2 | 4)
        v[ram("state_lam_ctl2")] = w(int.from_bytes(v[ram("state_lam_ctl2")], "little") & ~0x1000)
    return v


P = ("R6", "R7", "R8", "R9")
TESTS = [Case("Diag_LS_Up_Response", inputs, returns=(), preserves=P, runs=8000),
         Case("Diag_LS_Down_Response", inputs, returns=(), preserves=P, runs=8000),
         Case("Calc_LS_Cur_Up", inputs, returns=(), runs=100),
         Case("Calc_LS_Cur_Up_2", inputs, returns=(), runs=100),
         Case("Calc_LS_Cur_Down", inputs, returns=(), runs=100),
         Case("Calc_LS_Cur_Down_2", inputs, returns=(), runs=100)]
