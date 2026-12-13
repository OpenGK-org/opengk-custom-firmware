"""asw/knk/knk_iga.c against the assembly it replaced (knk_iga.a66).

The cylinder 0-3 (0 in a third of the runs: the means and the second
adaptation), the load zone 0-4; speed and load around their hysteresis,
the load at its maximum in most runs (the control enabled by the
calibration's minimum); the per-cylinder retards, steps, limits and noise
levels around 8000h or random, the thresholds and knock intensities
around each other, the adaptation maps, the event indexes and the gains
random. The fault words clear in most runs, the hold and delay 0 in most;
the second adaptation's counters 0, 1 or random. The NVM block (as for
test_fmy) holds the four gains and their sum (right in most runs).
Diag_Knks_Cond runs as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "d561afd"     # last commit with the assembly version

BLK = 0xE000


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def words(xs):
    return b"".join(w(x) for x in xs)


def around(rng, x, spread):
    return rng.choice((x, x + rng.randint(-spread, spread), rng.getrandbits(16)))


def inputs(rng):
    n, m = rng.getrandbits(8), rng.getrandbits(8)
    v = {ram("ctr_cyl_knk"): b(rng.choice((0, 0, 1, 2, 3))),
         ram("idx_knk_load_zone"): b(rng.randint(0, 4)),
         ram("n_32"): b(n), ram("n_knk"): b(around(rng, n, 4)),
         ram("maf_word_byte_1_"): b(rng.choice((0xFF, 0xFF, m))), ram("maf_knk"): b(rng.choice((0xFF, 0xFF, m))),
         ram("tco"): b(rng.getrandbits(8)),
         ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & ~(0x800 if rng.random() < 0.9 else 0)),
         ram("lv_pl"): w(rng.getrandbits(16) & ~(0x1010 if rng.random() < 0.9 else 0)),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4004 | (0x200 if rng.random() < 0.9 else 0)),
         ram("lv_cam_ad_avl_nvmy_ivvt"): w(rng.getrandbits(16)),
         ram("lv_iga_tra_knk"): w(rng.getrandbits(16)), ram("lv_ch"): w(rng.getrandbits(16)),
         ram("lv_err_tps_det"): w(rng.getrandbits(16)), ram("iga_knk_max_cor_ext"): b(rng.getrandbits(8)),
         ram("fac_iga_max_knk"): b(rng.getrandbits(8)),
         ram("iga_ad2_knk"): b(rng.choice((0x80, 0x7F, rng.getrandbits(8)))),
         ram("iga_mv_knk"): b(rng.choice((0x80, rng.getrandbits(8)))),
         ram("hold_iga_knk"): b(rng.choice((0, 0, 0, 1, 4))),
         ram("dly_iga_adj_knk_diag"): b(rng.choice((0, 0, 0, 1, 0xC7, 0xC8, rng.getrandbits(8)))),
         ram("flags_knk_cyl_chg"): b(rng.getrandbits(8)),
         ram("ctr_ad2_inc_knk"): w(rng.getrandbits(16)), ram("ctr_ad2_dec_knk"): w(rng.getrandbits(16)),
         ram("cycnr_ad2_inc_knk"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("cycnr_ad2_dec_knk"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("n_grd"): b(rng.getrandbits(8)), ram("tps_grd_abs"): b(rng.getrandbits(8)),
         ram("t_tps_tra_knk"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("ctr_knk_ad_cyc"): b(rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))),
         ram("nl_knk_ad_ref"): w(rng.getrandbits(16)),
         0xCBF2: words(around(rng, 0x8000, 0x2000) for _ in range(4)),           # noise levels
         0xCBFA: words(around(rng, 0x8000, 0x800) for _ in range(4)),            # retards
         0xCC02: words(around(rng, 0x8000, 0x800) for _ in range(4)),            # steps
         0xCC0A: words(rng.getrandbits(16) for _ in range(4)),                   # limits
         0xC2FD: bytes(rng.choice((0x80, rng.getrandbits(8))) for _ in range(4)),
         0xC304: bytes(rng.choice((0, 1, 0xFF, rng.getrandbits(8))) for _ in range(4)),
         0xC309: bytes(rng.getrandbits(8) for _ in range(4)),
         0xF395: bytes(rng.getrandbits(8) for _ in range(0xF0)),                 # adaptation maps
         "cal": {cal("c_swi_ad_knk"): b(rng.choice((0, 0, 0, 1)))}}
    thd = [rng.getrandbits(8) for _ in range(4)]
    v[0xC310] = bytes(thd)
    v[0xFBB4] = words(rng.choice((t << 8 | rng.getrandbits(8), (t << 9) + rng.randint(-0x100, 0x100),
                                  rng.getrandbits(16))) for t in thd)
    for n_, mask in (("lv_dur_igc_0_err", 0x1FF), ("lv_cam_err", 0x7C0F), ("lv_lam_lim_1_err", 0x2083),
                     ("lv_diag_trip_avl_ivvt", 0x38)):
        v[ram(n_)] = w(rng.getrandbits(16) & ~(mask if rng.random() < 0.85 else 0))
    for n_ in ("crk_lih_act", "cam_err_lih", "lv_knk_c2fa"):
        v[ram(n_)] = b(0 if rng.random() < 0.85 else rng.getrandbits(8))
    # the NVM block: the gains at 5D2H, their sum at 5D6H
    v[ram("nvm_blk_off")] = w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000)))
    v[ram("nvm_blk_pag")] = w(3)
    g = bytes(rng.getrandbits(8) for _ in range(4))
    v[BLK + 0x5D2] = g + w(crc(g) if rng.random() < 0.8 else rng.getrandbits(16))
    c = v["cal"]
    z, cyl = int.from_bytes(v[ram("idx_knk_load_zone")], "little"), v[ram("ctr_cyl_knk")][0]
    if z < 4 and rng.random() < 0.3:
        # the window's begin and end maps constant, the end on the begin
        k = rng.randint(0, 0x60)
        c[cal("id_knkwb_%d__n__maf" % z)] = b(k) * 20
        c[cal("id_knkwe_%d__n__maf" % z)] = b(k + rng.choice((-1, 0, 1))) * 20
    if rng.random() < 0.3:
        # the gain map constant, the adaptation taking the sum to 3Fh
        t = rng.randint(0x20, 0x50)
        c[cal("ip_gain_knk_%d__n__maf" % cyl)] = b(t) * 64
        ga = bytearray(v[0xC304])
        ga[cyl] = (0x3F - t + rng.choice((-1, 0, 1))) & 0xFF
        v[0xC304] = bytes(ga)
    for n_, mask in (("lv_dur_igc_0_err", 0x1FF), ("lv_cam_err", 0x7C0F), ("lv_lam_lim_1_err", 0x2083),
                     ("lv_diag_trip_avl_ivvt", 0x38)):
        if rng.random() < 0.1:
            # one of the fault bits alone
            bit = rng.choice([1 << i for i in range(16) if mask >> i & 1])
            v[ram(n_)] = w(int.from_bytes(v[ram(n_)], "little") & ~mask | bit)
    r = rng.random()
    if r < 0.45:
        targeted(rng, v, c, cyl, ("adapt", "limit", "noise")[int(r / 0.15)])
    return v


def clean(rng, v, c):
    """the control enabled, no faults, no transients"""
    for n_, mask in (("lv_dur_igc_0_err", 0x1FF), ("lv_cam_err", 0x7C0F), ("lv_lam_lim_1_err", 0x2083),
                     ("lv_diag_trip_avl_ivvt", 0x38), ("lv_cdn_diag_maf_dif_ch_int", 0x800), ("lv_pl", 0x10)):
        v[ram(n_)] = w(int.from_bytes(v[ram(n_)], "little") & ~mask)
    v[ram("lv_ecu_stat")] = w(int.from_bytes(v[ram("lv_ecu_stat")], "little") | 0x200)
    for n_ in ("crk_lih_act", "cam_err_lih", "lv_knk_c2fa", "dly_iga_adj_knk_diag", "n_grd", "tps_grd_abs",
               "t_tps_tra_knk"):
        v[ram(n_)] = b(0)
    v[ram("lv_cam_ad_avl_nvmy_ivvt")] = w(int.from_bytes(v[ram("lv_cam_ad_avl_nvmy_ivvt")], "little") & ~0xC0)
    c[cal("ip_maf_min_knk__n__tco")] = b(0) * 32
    c[cal("id_n_grd_max_knk__n")] = b(1) * 10
    c[cal("c_swi_ad_knk")] = b(0)


def setw(v, a, i, x):
    m = bytearray(v[a])
    m[2 * i:2 * i + 2] = w(x)
    v[a] = bytes(m)


def setb(v, a, i, x):
    m = bytearray(v[a])
    m[i] = x & 0xFF
    v[a] = bytes(m)


def targeted(rng, v, c, cyl, mode):
    clean(rng, v, c)
    avl = int.from_bytes(v[ram("lv_cam_ad_avl_nvmy_ivvt")], "little")
    s = rng.randint(0, 0x20)
    c[cal("id_iga_dec_knk_1__n")] = b(s) * 3
    c[cal("ip_iga_max_knk__n__maf")] = b(0x10) * 16
    v[ram("lv_ch")] = w(int.from_bytes(v[ram("lv_ch")], "little") & ~8)
    if mode == "adapt":
        # speed and load 0 (the map cell 0 of the cylinder), the limit 8000h
        # with the step 8000h: the adaptation's thresholds around them
        c[cal("c_n_iga_hys_knk")] = b(0xFF)
        c[cal("c_maf_iga_hys_knk")] = b(0xFF)
        m = rng.choice((0, 0, rng.randint(1, 0x40)))
        c[cal("id_maf_min_ad_knk__n")] = b(m) * 10
        for n_ in ("n_32", "n_knk", "maf_knk"):
            v[ram(n_)] = b(0)
        v[ram("maf_word_byte_1_")] = b(m + rng.choice((-1, 0, 1)) if m else 0)
        v[ram("lv_cam_ad_avl_nvmy_ivvt")] = w(avl & ~0x4000 | (0x1000 if rng.random() < 0.7 else 0))
        sub = rng.random()
        if 0.3 <= sub < 0.6:
            cyl = 0
            v[ram("ctr_cyl_knk")] = b(0)
        setb(v, 0xC309, cyl, 0)
        c[cal("ip_iga_inc_knk__n")] = w(rng.randint(1, 0x400)) * 4
        c[cal("c_iga_ad1_thd_inc_knk")] = b(0x80 + rng.choice((-1, 0, 1, rng.randint(2, 16))))
        dd = rng.choice((-1, 0, 1, rng.randint(2, 8)))
        c[cal("c_iga_ad1_thd_dec_knk")] = b(s + dd)
        c[cal("c_iga_ad1_thd_fast_knk")] = b(dd + rng.choice((-1, 0, 1)))
        lg = rng.randint(1, 0xFF)
        c[cal("c_iga_ad1_lgrd_knk")] = b(lg)
        flags = v[ram("flags_knk_cyl_chg")][0] & ~(1 << cyl)
        if sub < 0.3:
            # the cell changed, the retard below the step down from it
            flags |= 1 << cyl
            setb(v, 0xF395, 60 * cyl, 0)
            setw(v, 0xCBFA, cyl, rng.randint(1, max(1, (lg << 6) - 1)))
        elif sub < 0.6:
            # the cell changed, the retards on it: the means and the second
            # adaptation's thresholds on them
            flags |= 1 << cyl
            cell = rng.randint(0x40, 0xC0)
            setb(v, 0xF395, 60 * cyl, cell)
            for i in range(4):
                setw(v, 0xCBFA, i, cell << 8)
            c[cal("c_iga_ad2_thd_inc_knk")] = b(cell + rng.choice((-1, 0, 1)))
            c[cal("c_iga_ad2_thd_dec_knk")] = b(cell + rng.choice((-1, 0, 1)))
            mx = rng.randint(0x40, 0x7F)
            c[cal("c_iga_ad2_max_knk")] = b(mx)
            v[ram("iga_ad2_knk")] = b(mx + rng.choice((-1, 0, 1)))
            v[ram("cycnr_ad2_inc_knk")] = w(rng.choice((0, 1)))
            v[ram("cycnr_ad2_dec_knk")] = w(rng.choice((0, 1)))
        v[ram("flags_knk_cyl_chg")] = b(flags)
    elif mode == "limit":
        # the retard above the limit 8000h, the step taking it onto it
        j = rng.randint(1, 0x40)
        ret = 0x8000 + (j << 8)
        setw(v, 0xCBFA, cyl, ret)
        v[ram("iga_ad2_knk")] = b(0x80)
        v[ram("lv_cam_ad_avl_nvmy_ivvt")] = w(avl | 0x4000)
        v[ram("hold_iga_knk")] = b(0)
        e = rng.choice((-1, 0, 1))
        if rng.random() < 0.5:
            # degraded: the step down from the step's high byte
            v[ram("crk_lih_act")] = b(1)
            v[ram("fac_iga_max_knk")] = b(0)
            setw(v, 0xCC02, cyl, ((s - 0x80 - j + e) & 0xFF) << 8 | rng.getrandbits(8))
        else:
            setw(v, 0xFBB4, cyl, rng.getrandbits(8))           # below the threshold
            setb(v, 0xC310, cyl, rng.randint(1, 0xFF))
            v[ram("lv_iga_tra_knk")] = w(int.from_bytes(v[ram("lv_iga_tra_knk")], "little") | 4)
            v[ram("iga_mv_knk")] = b(0x80)
            c[cal("c_iga_dif_min_max_knk")] = b(0xFF)
            setw(v, 0xCC02, cyl, (0x8000 - (j << 8) + e) & 0xFFFF)
    else:
        # the noise levels on the reference's thresholds, the gains on theirs
        n = rng.randint(1, 0xFE)
        v[ram("n_32")] = b(n)
        v[ram("n_knk")] = b(n)
        c[cal("c_knk_ad_n_min")] = b(0)
        c[cal("c_knk_ad_n_max")] = b(0xFF)
        k = rng.getrandbits(8)
        c[cal("c_knk_ad_ctr")] = b(k)
        v[ram("ctr_knk_ad_cyc")] = b(k + rng.choice((-1, 0, 1)))
        ref = rng.randint(0x3000, 0xC000)
        c[cal("ip_nl_knk_ad")] = w(ref) * 4
        thd = rng.randint(0, 0x1000)
        c[cal("c_nl_knk_ad_thd")] = w(thd)
        gmax, gmin = rng.randint(0, 0x40), rng.randint(-0x40, 0)
        c[cal("c_knk_cmd_gain_ad_max")] = b(gmax)
        c[cal("c_knk_cmd_gain_ad_min")] = b(gmin)
        for i in range(4):
            setw(v, 0xCBF2, i, ref + rng.choice((1, -1)) * (thd + rng.choice((-1, 0, 1))))
            setb(v, 0xC304, i, rng.choice((gmax, gmin)) + rng.choice((-1, 0, 1)))
        # the cylinder's level held (the knock intensity on it), the minimum on it
        nl = int.from_bytes(v[0xCBF2][2 * cyl:2 * cyl + 2], "little")
        setw(v, 0xFBB4, cyl, nl)
        c[cal("c_nl_min_diag")] = b((nl >> 8) + rng.choice((-1, 0, 1)))


TESTS = [Case("Calc_IGA_Adj_Knk", inputs, returns=(), runs=12000),
         Case("Init_Knock_State", inputs, returns=(), runs=100),
         Case("Init_IGA_Knk_Adapt", inputs, returns=(), runs=100),
         Case("Restore_Knks_Gain_NVM", inputs, returns=(), runs=1000),
         Case("Dec_IGA_Knk_Diag_Dly", inputs, returns=(), runs=200)]
