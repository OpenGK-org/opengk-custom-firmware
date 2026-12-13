"""asw/dtp/dtp_cp.c against the assembly it replaced (dtp_cp.a66).

The sample ring (0F7EEH) random 10-bit around a level, its index 0-15;
the pressure ring (0F80EH) random, its index 0-3; the range and valve
thresholds (set in calibration) around the mean; the window's spans and
sample counter around their limits, the noise state 0-4; the flags
random, lv_ecu_stat bit 14 clear (EEPROM writes); in a fifth of the runs
the window evaluated with the speed at its limit. The DTC routines run as
they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "3c575bc"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    lvl = rng.randint(0, 1023)
    ring = [min(1023, max(0, lvl + rng.randint(-3, 3))) for _ in range(16)]
    mean = lvl
    near = lambda x, d=2: (x + rng.randint(-d, d)) & 0xFFFF   # noqa: E731
    vdtp = rng.choice((mean, rng.getrandbits(10)))
    v = {0xF7EE: b"".join(w(x) for x in ring), 0xF80E: b"".join(w(rng.getrandbits(16)) for _ in range(4)),
         ram("idx_cp_prs_ring"): b(rng.randint(0, 15)), ram("idx_dtp_ring"): b(rng.randint(0, 3)),
         ram("adc_cp_prs"): w(rng.getrandbits(16)),
         ram("conf_diagcp"): b(rng.choice((0, 1, 1, 1))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000 | (0x1000 if rng.random() < 0.8 else 0)),
         ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16) & ~(0x800 if rng.random() < 0.7 else 0)),
         ram("lv_cps_err"): w(rng.getrandbits(16) & ~(0x43C0 if rng.random() < 0.6 else 0)),
         ram("lv_cam_err"): w(rng.getrandbits(16) & ~(0x180 if rng.random() < 0.6 else 0)),
         ram("lv_inh_int_puc_1"): w(rng.getrandbits(16) & ~(0x60 if rng.random() < 0.6 else 0)),
         ram("lv_pl"): w(rng.getrandbits(16)), ram("lv_act_diagcps"): w(rng.getrandbits(16)),
         ram("t_v_dtp_mes"): b(rng.choice((0, 1, 4, 5, rng.getrandbits(8)))),
         ram("v_dtp"): w(vdtp), ram("v_dtp_max_diag"): w(near(vdtp, 5)), ram("v_dtp_min_diag"): w(near(vdtp, 5)),
         ram("vs"): b(rng.getrandbits(8)), ram("vs_dtp_max_diag"): b(rng.getrandbits(8)),
         ram("maf_cps"): w(rng.getrandbits(16)), ram("maf_cps_max_diag"): w(rng.getrandbits(16)),
         ram("maf_cps_min_diag"): w(rng.getrandbits(16)),
         ram("nr_dtp_con_diag_sample"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("cdn_dtp_noise_state_diag"): b(rng.choice((0, 1, 2, 3, 4))),
         ram("tam"): b(rng.getrandbits(8)), ram("abc_dtp_noise"): b(rng.getrandbits(8)),
         ram("dtp_sword"): w(rng.getrandbits(16)), ram("dtp_ofs"): w(rng.getrandbits(16)),
         "cal": {cal("c_v_dtp_max_diag"): w(near(mean)), cal("c_v_dtp_min_sov"): w(near(mean)),
                 cal("c_v_dtp_min_diag"): w(near(mean)), cal("c_t_v_dtp_mes"): b(rng.choice((0, 1, 5))),
                 cal("c_tam_min_diagcp"): b(rng.getrandbits(7)),
                 cal("c_maf_cps_dif_min_diag"): w(rng.getrandbits(15)),
                 cal("c_v_dtp_min_con_diag"): w(rng.getrandbits(10)),
                 cal("c_vs_dtp_diag"): b(rng.getrandbits(7)),
                 cal("c_v_dtp_plaus_con_diag"): w(rng.getrandbits(4)),
                 cal("c_nr_dtp_con_diag_sample"): b(rng.getrandbits(8)),
                 cal("c_abc_inc_dtp_noise"): b(rng.choice((1, 50, 0xFF))),
                 cal("c_abc_max_dtp_noise"): b(rng.choice((0, 0x80, 0xFF, rng.getrandbits(8))))}}
    if rng.random() < 0.2:
        # the window evaluated, the speed exactly at its limit
        vmax = rng.randint(1, 255)
        v.update({ram("nr_dtp_con_diag_sample"): b(0), ram("lv_cps_err"): w(0), ram("lv_cam_err"): w(0),
                  ram("lv_inh_int_puc_1"): w(0), ram("lv_cdn_diag_maf_dif_ch_int"): w(0), ram("lv_ecu_stat"): w(0x1000),
                  ram("tam"): b(0xFF), ram("vs"): b(0), ram("vs_dtp_max_diag"): b(vmax),
                  ram("maf_cps"): w(100), ram("maf_cps_max_diag"): w(200), ram("maf_cps_min_diag"): w(50),
                  ram("v_dtp"): w(rng.randint(1, 1023))})
        v["cal"].update({cal("c_vs_dtp_diag"): b(vmax + rng.choice((-1, 0, 0, 1))), cal("c_tam_min_diagcp"): b(0),
                         cal("c_maf_cps_dif_min_diag"): w(0), cal("c_v_dtp_min_con_diag"): w(0)})
    return v


def setdtc(rng):
    v = inputs(rng)
    v.update({"R12": rng.choice((0, 1, 1, 2)) | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0),
              "R13": rng.choice((0, 1)) | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0)})
    return v


TESTS = [Case("DiagCP_Acq_Dtp", inputs, returns=(), runs=8000),
         Case("Diag_DTC_DTP_Plaus_Noise", setdtc, returns=(), runs=3000),
         Case("Acq_DiagCP_Pressure", inputs, returns=(), near=True, runs=200),
         Case("Fill_DTP_Ring", lambda rng: {"R12": rng.getrandbits(16), ram("idx_dtp_ring"): b(rng.getrandbits(8))},
              returns=(), near=True, runs=200)]
