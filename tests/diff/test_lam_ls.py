"""asw/lam/lam_ls.c against the assembly it replaced (lam_ls.a66).

p_lam_bank1 points to the structure at 0C74CH (as in the firmware; the
carrier check uses that address directly). The signal, its envelopes,
thresholds and hysteresis around each other (the envelopes close together
in some runs, so the thresholds go to the middle), the step ring's index
0-6 and its steps, the counters near FFh/FFFFh; the ADC (0FA78H) random;
state_lam_ctl/ctl2, the carrier word and the flags random; the event
ring's indices 0-1FH, equal or next to each other.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "b1231a0"     # last commit with the assembly version

BANK = 0xC74C


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    vls = rng.getrandbits(10)
    near = lambda x, d=3: (x + rng.randint(-d, d)) & 0xFFFF if rng.random() < 0.7 else rng.getrandbits(16)  # noqa: E731
    env = vls << 6
    hys = rng.getrandbits(10)
    up, lo = (env + rng.randint(0, 3 * hys)) & 0xFFFF, (env - rng.randint(0, 3 * hys)) & 0xFFFF
    cw = {n: rng.getrandbits(10) for n in ("c_vls_afr_min_diag", "c_vls_afl_max_diag", "c_vls_afl_ready",
                                           "c_vls_afr_ready", "c_r_min_ls_ready", "c_vls_afr", "c_vls_afl")}
    wr = rng.randrange(32)
    v = {ram("p_lam_bank1"): w(BANK),
         BANK + 0x6A: w(rng.choice((vls, near(cw[rng.choice(list(cw))])))),
         BANK + 0x82: w(near(vls, 20)), BANK + 0x92: b(rng.choice((rng.randrange(7), 5, 6))),
         BANK + 0x84: b"".join(w(rng.randint(-3000, 3000)) for _ in range(6)),
         BANK + 0x90: w(rng.getrandbits(16)), BANK + 0x7C: w(rng.randint(-3000, 3000)),
         BANK + 0x7E: w(rng.randint(-3000, 3000)),
         BANK + 0x72: w(near(vls)), BANK + 0x74: w(near(vls)),
         BANK + 0x76: w(up), BANK + 0x78: w(lo), BANK + 0x7A: w(hys),
         BANK + 0x70: w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(8), rng.getrandbits(16)))),
         BANK + 0x6D: bytes(rng.choice((0xFF, 0xFE, rng.getrandbits(8))) for _ in range(3)),
         BANK + 0x93: b(rng.getrandbits(8)), BANK + 0xC6: w(near(cw["c_r_min_ls_ready"])),
         ram("adc_vls_up"): w(rng.getrandbits(16)),
         ram("tq_lo_wr"): b(wr), ram("tq_lo_rd"): b(rng.choice((wr, (wr + 1) & 0x1F, rng.randrange(32)))),
         ram("teg_dyn"): w(rng.getrandbits(16)), ram("n_32"): b(rng.getrandbits(8)),
         ram("maf_word_byte_1_"): b(rng.getrandbits(8)), ram("tco_st"): b(rng.getrandbits(8)),
         ram("conf_lam"): b(rng.choice((0, 1))),
         ram("dtc_st_lsh_up"): b(rng.getrandbits(8)), ram("dtc_done_vls_up_stk"): b(rng.getrandbits(8)),
         "cal": {**{cal(n): w(x) for n, x in cw.items()},
                 cal("c_ctr_vls_up_afl_cyc_min"): w(rng.getrandbits(8)),
                 cal("c_vls_up_mmv_hys_min"): w(rng.getrandbits(8)),
                 cal("c_temp_min_ls_up"): w(rng.getrandbits(16))}}
    for n in ("lv_err_com_resp_imob", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "state_lam_ctl", "state_lam_ctl2",
              "lam_bank_1_ls_up_ls_up_carrier", "lv_cp_set_close", "sched_flags"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(int.from_bytes(v[ram("lv_cdn_diag_maf_dif_ch_int")], "little")
                                                 & ~0x800)
        v[ram("lv_pl")] = w((int.from_bytes(v[ram("lv_pl")], "little") | 0x200) & ~(4 if rng.random() < 0.7 else 0))
    if rng.random() < 0.25:
        # the heated sensor's readiness on its lean limit
        v[ram("lam_bank_1_ls_up_ls_up_carrier")] = w(int.from_bytes(v[ram("lam_bank_1_ls_up_ls_up_carrier")],
                                                                     "little") | 0x800)
        v[ram("teg_dyn")] = w(0xFFFF)
        v["cal"][cal("c_temp_min_ls_up")] = w(0)
        v["cal"][cal("c_vls_afr_min_diag")] = w(0x3FF)
        v[BANK + 0x6A] = w(cw["c_vls_afl_max_diag"] + rng.randint(-1, 1))
    return v


TESTS = [Case("Calc_LS_Up_Amplitude", inputs, returns=(), runs=8000),
         Case("Calc_LS_Up_Switching", inputs, returns=(), runs=4000),
         Case("Calc_LS_Up_Carrier", inputs, returns=(), runs=3000),
         Case("Queue_LS_Up_Carrier", inputs, returns=(), runs=500),
         Case("Acq_LS_Up_Voltage", inputs, returns=(), runs=200),
         Case("Init_LS_Up_Struct", inputs, returns=(), runs=200),
         Case("Reset_Dfd6a_070", inputs, returns=(), runs=200),
         Case("CanPurge_Set_Close_4", inputs, returns=(), runs=300)]
