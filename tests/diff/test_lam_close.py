"""asw/lam/lam_close.c against the assembly it replaced (lam_close.a66).

The bank structure at 0C74CH (p_lam_bank1 pointing at it in most runs):
the adaptation values 0, small or random, the phase 0, 1, 2 or random,
the P-jump counter a step or two either side of its snapshot plus the
calibrated count, the limit timers on their limits (x10), ti_lam around
the lambda limits, the delay inputs so the delay left is about 0, either
sign, or past 16 bits. The condition words random (each bit half the
time), the speed and air mass around the adaptation's ranges, the purge
states 0, 1 or random. R6 and R7 (the caller's, see lam_close.c) random,
R6-R9 compared after the call.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "650ff6d"     # last commit with the assembly version

BANK = 0xC74C


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def pick(rng, *xs):
    return rng.choice(xs + (rng.getrandbits(16),))


def near(rng, x, d=2):
    return (x + rng.randint(-d, d)) & 0xFFFF


def inputs(rng):
    s = bytearray(rng.getrandbits(8) for _ in range(0x68))
    c = {}

    def put(k, x):
        s[k:k + 2] = w(x)

    for k in (0x16, 0x18, 0x3C, 0x3E):
        put(k, pick(rng, 0, 1, 0xFFFF, rng.randint(-0x800, 0x800)))
    s[0x34] = rng.choice((0, 0, 1, 1, 2, rng.getrandbits(8)))
    # the P-jump counter against its snapshots and the calibrated counts
    p = rng.getrandbits(8)
    s[0x22] = p
    for snap, lim in ((0x23, "c_lam_sum_p_lam_mv"), (0x26, "c_lam_sum_p_is"),
                      (0x27, rng.choice(("c_lam_ad_sum_p", "c_lam_ad_sum_p_is")))):
        n = rng.getrandbits(4)
        s[snap] = (p - n - rng.choice((-1, 0, 1, 0, rng.getrandbits(8)))) & 0xFF
        c[cal(lim)] = b(n)
    for t, lim in ((0x36, "c_t_dly_lam_lim_vls_diag"), (0x38, "c_lam_cycnr_cps_close")):
        n = rng.getrandbits(5)
        c[cal(lim)] = b(n)
        put(t, pick(rng, 0, near(rng, 10 * n, 1)))
    # ti_lam around the limits
    lo, hi = rng.randint(-0x4000, 0x1000), rng.randint(-0x1000, 0x4000)
    put(0x12, lo)
    put(0x14, hi)
    put(0x40, rng.choice((near(rng, lo, 1), near(rng, hi, 1), rng.getrandbits(16))))
    # the delay inputs: what is left of the delay about 0, negative or past 16 bits
    dly = rng.getrandbits(16)
    c[cal("c_t_lam_dly_neg_is")] = w(dly)
    c[cal("c_t_lam_dly_neg_is_at")] = w(dly)
    c[cal("c_t_lam_dly_pos_is")] = w(rng.choice((dly, rng.getrandbits(16))))
    c[cal("c_t_lam_dly_pos_is_at")] = w(rng.getrandbits(16))
    m48 = rng.randint(-0x8000, 0x7FFF)
    put(0x48, m48)
    put(0x62, (dly - m48 + rng.choice((0, 1, -1, rng.randint(-0x400, 0x400)))) & 0xFFFF
        if rng.random() < 0.6 else rng.getrandbits(16))
    v = {BANK: bytes(s),
         ram("p_lam_bank1"): w(BANK if rng.random() < 0.95 else BANK + 2 * rng.randint(-8, 8)),
         ram("tco"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)),
         ram("tia"): b(rng.getrandbits(8)), ram("n_32"): b(rng.getrandbits(8)),
         ram("maf_word_byte_1_"): b(rng.getrandbits(8)),
         ram("conf_lam"): b(rng.choice((0, 1, rng.getrandbits(8)))),
         ram("cp_state"): w(pick(rng, 0, 1, 2)), ram("cp_tra_state"): w(pick(rng, 0, 0)),
         ram("flow_sp_cps"): w(pick(rng, 0, 0)),
         "R6": rng.getrandbits(16), "R7": rng.getrandbits(16)}
    for n in ("state_lam_ctl", "state_lam_ctl2", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_conf_mis",
              "lv_fcut_fast", "lv_cam_ad_di_ivvt", "lv_act_diagcps", "lv_cp_set_close", "state_out_act",
              "lv_err_maf_tps_ratio_2", "lv_maf_puls", "lv_inh_int_puc_1"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        # the adaptation's conditions met
        for n, bits in (("lv_cam_ad_di_ivvt", 0x100), ("state_lam_ctl", 0x21)):
            v[ram(n)] = w(int.from_bytes(v[ram(n)], "little") | bits)
        for n, bit in (("lv_err_maf_tps_ratio_2", 0x20), ("lv_maf_puls", 1), ("lv_fcut_fast", 0x2000),
                       ("lv_inh_int_puc_1", 4)):
            v[ram(n)] = w(int.from_bytes(v[ram(n)], "little") & ~bit)
    # the speed and air mass around the adaptation's ranges
    nn, mm = rng.getrandbits(16), rng.getrandbits(16)
    v[ram("n_C93C")] = w(nn)
    v[ram("maf_word")] = w(mm)
    for k in ("c_ti_n_ad_add_max", "c_ti_n_ad_fac_max", "c_ti_n_ad_fac_min"):
        c[cal(k)] = w(rng.choice((near(rng, nn, 1), rng.getrandbits(16))))
    for k in ("c_ti_maf_ad_add_max", "c_ti_maf_ad_fac_max", "c_ti_maf_ad_fac_min", "c_ti_maf_ad_max"):
        c[cal(k)] = w(rng.choice((near(rng, mm, 1), rng.getrandbits(16))))
    t = rng.getrandbits(8)
    v[ram("tco")] = b(t)
    c[cal("c_ti_tco_ad_min")] = b(rng.choice((t, t - 1, t + 1, rng.getrandbits(8))))
    if rng.random() < 0.3:
        # the purge-close temperature curves constant, on the coolant temperature
        for k in ("ip_tco_lam_min__tco_st", "ip_tco_lam_min_is__tco_st"):
            c[cal(k)] = bytes([(t + rng.choice((-1, 0, 1))) & 0xFF] * 6)
    ti = rng.getrandbits(8)
    v[ram("tia")] = b(ti)
    c[cal("c_ti_tia_ad_max")] = b(rng.choice((ti, ti + 1, rng.getrandbits(8))))
    for k in ("c_lam_ini_min", "c_lam_ini_max", "c_lam_max", "c_lam_min", "c_ti_ad_add_max",
              "c_ti_ad_add_min", "c_ti_ad_fac_max", "c_ti_ad_fac_min"):
        c[cal(k)] = w(rng.choice((rng.randint(-0x2000, 0x2000), rng.getrandbits(16))))
    v["cal"] = c
    return v


def regulation(rng):
    v = inputs(rng)
    v["R12"] = BANK
    return v


P = ("R6", "R7", "R8", "R9")
TESTS = [Case("Calc_Lam_Ctl_Limits", inputs, returns=(), preserves=P, runs=8000),
         Case("LamCtl_Regulation", regulation, returns=(), preserves=P, runs=8000),
         Case("Calc_TI_AD_ADD_MMV", inputs, returns=(), preserves=P, runs=8000),
         Case("Set_lv_cp_set_close", regulation, returns=(), near=True, runs=300),
         Case("CanPurge_Set_Close_2", inputs, returns=(), preserves=P, runs=2000),
         Case("Reset_lam_bank_1_lam_up_ti_ad_ad_c6c", inputs, returns=(), runs=100),
         Case("Reset_Dc788_c76", inputs, returns=(), runs=100),
         Case("Reset_Lam_Close", inputs, returns=(), runs=100)]
