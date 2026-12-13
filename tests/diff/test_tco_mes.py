"""asw/tco_mes.c (Acq_TCO_Mes, was in asw/tia.c) against the assembly it replaced (tia.a66 and sub.a66).

Acq_TCO_Mes (near; vs_seq.c calls it). The ADC sum and count (0, small or
random: one DIVLU, overflow included); the coolant map constant in most
runs, its limits, the intake air and the taken-over value around it; the
flag words random or with the fault bits clear; eng_state 0-3; the
substitute's state 0-6 or random, its debounce counter 0-2 or random, the
model around its clamp and the start temperature; the spreads' maps
constant against the spreads; tco around the substitute's tolerance; the
start temperatures around the close-start limit; the step maps 0 in some
runs with the model on the cooling floor or one above it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "428df47"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=8):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def inputs(rng):
    c, v = {}, {}
    m = rng.getrandbits(8)
    if rng.random() < 0.8:
        c[cal("ip_tco__vtco")] = b(m) * 32
    c[cal("c_tco_max_diag")] = b(near(rng, m))
    c[cal("c_tco_min_diag")] = b(near(rng, m))
    c[cal("c_tia_tco_diag")] = b(rng.getrandbits(8))
    t = rng.choice((m, m + 1, m - 1, m + 5, m - 5, rng.getrandbits(8)))
    c[cal("c_tco_grd_max_diag")] = b(rng.choice((abs(m - t), abs(m - t) - 1, rng.getrandbits(8))))
    z = rng.choice((m, m + 2, m - 2, rng.getrandbits(8)))
    c[cal("c_tco_mes_grd_max_diag")] = b(rng.choice((abs(m - z), abs(m - z) - 1, rng.getrandbits(8))))
    c[cal("c_tco_sub_tol_diag")] = b(rng.choice((t, t + 1, t - 1, 0xFF, rng.getrandbits(8))))
    st, ist = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_tco_st_tco_sub_min")] = w(rng.choice((ist << 8, (ist << 8) - 1, 0, rng.getrandbits(16))))
    c[cal("c_tia_tco_dif_min_tco_sub")] = w(rng.choice((abs(st - ist) << 8, (abs(st - ist) << 8) + 1,
                                                       0xFFFF, rng.getrandbits(16))))
    for k in ("c_t_tco_sub_is_1", "c_t_tco_sub_is_2", "c_t_tco_sub_puc"):
        c[cal(k)] = w(rng.choice((1, 2, rng.getrandbits(16))))
    if rng.random() < 0.6:
        c[cal("ip_tco_sub_dif_min_diag__tco_st")] = w(rng.choice((0, 0x100, rng.getrandbits(16)))) * 6
        c[cal("ip_tco_mes_dif_min_diag__tco_st")] = b(rng.choice((0, 3, rng.getrandbits(8)))) * 6
    word = rng.choice((0xFE00, 0xFDFF, 0xFE01, st << 8, (st << 8) + 0x40, rng.getrandbits(16)))
    if rng.random() < 0.2:
        # no warm-up step: the cooling's floor on the model's last bit
        c[cal("ip_tco_sub_inc_diag_fast__maf_kgh")] = bytes(12)
        c[cal("ip_tco_sub_inc_diag_slow__maf_kgh")] = bytes(12)
        word = rng.choice(((st << 8) + 1, st << 8))
    clear = rng.random() < 0.5
    for k in ("lv_cam_err", "lv_lam_lim_1_err", "lv_n_max_isa_err", "lv_inh_fsd_cp"):
        x = rng.getrandbits(16)
        if clear:
            x &= {"lv_cam_err": ~0x7C00, "lv_lam_lim_1_err": ~3, "lv_n_max_isa_err": ~0x2210,
                  "lv_inh_fsd_cp": ~0x200}[k]
        v[ram(k)] = w(x)
    v.update({ram("tco_adc_sum"): w(rng.getrandbits(rng.choice((8, 10, 16)))),
              ram("tco_adc_cnt"): b(rng.choice((0, 1, 4, 16, 64, rng.getrandbits(8)))),
              ram("sched_flags2"): w(rng.getrandbits(16) | (0x4000 if rng.random() < 0.7 else 0)),
              ram("lv_ecu_stat"): w((rng.getrandbits(16) | (0x200 if rng.random() < 0.7 else 0)) & ~0x4000),
              ram("lv_pl"): w(rng.getrandbits(16)),
              ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)),
              ram("tia"): b(rng.getrandbits(8)), ram("tco"): b(t), ram("tco_mes_z"): b(z),
              ram("tco_diag_ena"): b(rng.choice((0, rng.getrandbits(8)))),
              ram("eng_state"): b(rng.choice((0, 1, 2, 3, 3, rng.getrandbits(8)))),
              ram("t_dly_tco_sub"): b(rng.choice((0, 0, 0, 1, rng.getrandbits(8)))),
              ram("tco_sub_state"): b(rng.choice((0, 1, 2, 3, 4, 5, 6, rng.getrandbits(8)))),
              ram("tco_sub_deb_ctr"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
              ram("tco_sub_word"): w(word), ram("tco_st"): b(st), ram("tia_st"): b(ist),
              ram("tco_mes_min_diag"): b(near(rng, m)), ram("tco_mes_max_diag"): b(near(rng, m)),
              ram("tco_sub_min_diag"): w(near(rng, word, 16)), ram("tco_sub_max_diag"): w(near(rng, word, 16)),
              "cal": c})
    return v


TESTS = [Case("Acq_TCO_Mes", inputs, returns=(), near=True, runs=8000)]
