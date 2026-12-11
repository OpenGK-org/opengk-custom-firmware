"""asw/diag/diag_dur.c against the assembly it replaced (diag_dur.a66).

The group dividers 0 in most runs, the debounce bytes 0, 1, 2, 3 or
random; the condition words, the relay condition words and bytes, the
output states, the configuration bits and the injection mask random;
lv_ecu_stat bits 9 and 11 set in most runs (14 clear: EEPROM writes); the
heaters' duty bytes (0C918H, 0CE54H) and the battery voltage around their
calibrated windows (set here); the idle actuator's duty inside or outside
its window by the calibration's tables (targeted: the window's tables
constant, the duty on the edge; the exhaust temperature on its limit).
The DTC records run through
DTC_Update_Debounced as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "c45b3ab"     # last commit with the assembly version

DBC = ("dbc_isa_1", "dbc_isa_2", "dbc_slv_ivvt", "dbc_cps", "dbc_mil_imob", "dbc_sov", "dbc_igc0", "dbc_igc1", "dbc_igc2",
       "dbc_igc3", "dbc_mil", "dbc_rly_ac", "dbc_rly_fan_l", "dbc_rly_fan_h", "dbc_lsh_up", "dbc_lsh_down",
       "dbc_rly_efp")
WORDS = ("dtc_cond_s1", "dtc_cond_s2", "dtc_cond_s3", "dtc_rly_cond1", "dtc_rly_cond2", "state_out_fault",
         "lv_conf_mis", "lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_fmy_imob", "lv_can_bus_off_err",
         "dtc_st_grp_cp", "dtc_st_grp_igc", "dtc_st_grp_ecu", "dtc_st_grp_can", "dtc_grp_lam", "dtc_mil_req",
         "lv_cps_err", "lv_dur_igc_0_err", "lv_ecu_err", "lv_lam_lim_1_err")
BYTES = ("dtc_cond_rly_efp", "dtc_cond_mil", "dtc_cond_fan_l", "dtc_cond_fan_h", "dtc_cond_rly_ac", "dtc_st_cps",
         "dtc_st_sov", "dtc_st_igc0", "dtc_st_igc1", "dtc_st_igc2", "dtc_st_igc3", "dtc_st_rly_efp", "dtc_st_mil",
         "dtc_st_imob", "dtc_st_mil_imob", "dtc_st_rly_fan_l", "dtc_st_rly_fan_h", "dtc_st_rly_ac", "dtc_st_lsh_up",
         "dtc_st_lsh_down", "dtc_done_isa_1", "dtc_done_isa_2", "msk_inj_cyl_ok", "conf_cp", "conf_diagcp")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    vmin, vmax = rng.randint(50, 120), rng.randint(130, 220)
    pmin, pmax = rng.randint(0, 100), rng.randint(150, 255)
    v = {ram("dtc_test_result"): b(rng.choice((0, 1, 2, 4, 8))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000 | (0x0A00 if rng.random() < 0.8 else 0)),
         ram("n_32"): b(rng.choice((9, 10, rng.getrandbits(8)))),
         ram("lv_inj_pattern"): w(rng.getrandbits(16) & ~(0xFF if rng.random() < 0.7 else 0)),
         ram("conf_lam"): b(rng.choice((0, 1, 2, 2))), ram("conf_cat_eff"): b(rng.choice((0, 1, 1))),
         ram("vb"): b(rng.choice((vmin, vmin + 1, vmax, vmax - 1, rng.getrandbits(8)))),
         0xC916: w(rng.choice((1, 1, 0, rng.getrandbits(16)))) + b(rng.choice((pmin, pmin + 1, pmax - 1, pmax))),
         0xC74C + 0x106: w(rng.choice((2, 2, rng.getrandbits(16)))) +
         b(rng.choice((pmin, pmin + 1, pmax - 1, pmax))),
         ram("teg_dyn"): w(rng.getrandbits(16)), ram("temp_cat_word"): w(rng.getrandbits(16)),
         ram("isapwm_isa"): w(rng.getrandbits(16)),
         "cal": {cal("c_vb_min_lsh_diag"): b(vmin), cal("c_vb_max_lsh_diag"): b(vmax),
                 cal("c_pwm_lsh_up_min"): b(pmin), cal("c_pwm_lsh_up_max"): b(pmax),
                 cal("c_pwm_lsh_down_min"): b(pmin), cal("c_pwm_lsh_down_max"): b(pmax),
                 cal("c_t_dly_psd_isa"): b(rng.getrandbits(4))}}
    for n in ("div_dtc_g1", "div_dtc_g2", "div_dtc_g3"):
        v[ram(n)] = b(rng.choice((0, 0, 0, 1, rng.getrandbits(8))))
    for n in DBC:
        v[ram(n)] = b(rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8))))
    for n in WORDS:
        v[ram(n)] = w(rng.getrandbits(16))
    for n in BYTES:
        v[ram(n)] = b(rng.getrandbits(8))
    r = rng.random()
    if r < 0.2:
        # the idle actuator's window: its tables (92BCCH upper, 92BD4H
        # lower, 4 words each) constant, the duty on the upper value
        k = rng.randint(0x200, 0xFF00)
        v["cal"][0x92BCC] = w(k) * 4 + w(k - 0x100) * 4
        v[ram("isapwm_isa")] = w(k + rng.choice((-1, 0, 0, 1)))
        v[ram("lv_ecu_stat")] = w(0x0A00)
    elif r < 0.4:
        # the front heater's test with the exhaust temperature on its limit
        t = rng.getrandbits(16)
        v.update({ram("teg_dyn"): w(t), 0xC916: w(1) + b(pmin + 1), ram("dtc_cond_s1"): w(0x0200),
                  ram("dbc_lsh_up"): b(0), ram("div_dtc_g2"): b(0), ram("conf_lam"): b(1), ram("vb"): b(vmin + 1),
                  ram("lv_pl"): w(0), ram("lv_cdn_diag_maf_dif_ch_int"): w(0), ram("lv_ecu_stat"): w(0x0A00),
                  ram("dtc_st_lsh_up"): b(0)})
        v["cal"][cal("c_teg_dyn_min_lsh_diag")] = w(t + rng.choice((-1, 0, 0, 1)))
    return v


TESTS = [Case("Diag_DTC_CPS", inputs, returns=(), runs=8000),
         Case("Diag_DTC_ISA", inputs, returns=(), runs=4000),
         Case("Clamp_IGC_Dur_Min", inputs, returns=(), runs=300),
         Case("Clamp_IGC_Dur_Min_2", inputs, returns=(), runs=200),
         Case("Reset_Res_ISA", inputs, returns=(), runs=50)]
