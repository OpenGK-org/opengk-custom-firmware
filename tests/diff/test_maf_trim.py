"""asw/maf/maf_trim.c against the assembly it was split from (maf_s632.a66).

NVM_Restore_s632/NVM_Save_s632: the NVM block (nvm_blk_off/f892) in RAM
(page 3, 0D400H) as test_comm_s63a has it: the record at 632H-637H random
or plausible, its xor_routine sum at 638H mostly right; lv_ecu_stat bit 2
set in some runs; the saves' elevated writes recorded by address and
length and data (the two on the stack recorded as such), the block in
RAM compared.
Calc_MAF_Trim_EOL: the end-of-line voltage in page 0 (3F28H-3F2DH, erased
in the image) patched: the marker, the voltage and its complement right
in most runs, the voltage within 3FFH or beyond, the calibrated nominal
voltage and factor limits around the result; lv_maf_trim bit 7 and
lc_rst_maf_trim set in some runs.
Calc_MAF_Trim_State: the request, active, fault and trim words random
(lv_maf_trim bit 8 in most runs), the PWM bases and periods random, the
OCV's frequency equal to the last one, below 5, below 16EH or above (and
at the bounds); P6, PW0, PW1 and PW3 compared afterwards; the ignition
stage routines' calls recorded (they drive CC6).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "86585c2"

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def nvm(rng):
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3)}
    data = bytes((rng.choice((0, 1, rng.getrandbits(8))), rng.choice((0, 0xFF, rng.getrandbits(8))),
                  rng.getrandbits(8), rng.getrandbits(8), rng.choice((0x80, rng.getrandbits(8))), rng.getrandbits(8)))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x632] = data + s.to_bytes(2, "little")
    v.update({ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~rng.choice((4, 4, 0))),
              ram("lv_maf_trim"): w(rng.getrandbits(16)), ram("v_maf_trim"): w(rng.getrandbits(16)),
              ram("fac_maf_trim"): b(rng.getrandbits(8)), ram("state_maf_trim"): b(rng.getrandbits(8))})
    return v


def eol(rng):
    volt = rng.choice((rng.randint(0, 0x3FF), rng.randint(0x200, 0x300), 0x3FF, 0x400, rng.getrandbits(16)))
    hi, lo = volt >> 8, volt & 0xFF
    page0 = bytes((rng.choice((0, 0, 0, 1)), rng.choice((0xFF, 0xFF, 0xFF, 0, rng.getrandbits(8))), hi, lo,
                   hi ^ rng.choice((0xFF, 0xFF, 0xFF, 0xFE)), lo ^ rng.choice((0xFF, 0xFF, 0xFF, 0x7F))))
    nom = rng.choice((0x280, rng.randint(0x100, 0x3FF), rng.getrandbits(16)))
    fmin, fmax = sorted((rng.getrandbits(8), rng.getrandbits(8)))
    return {("linear", 0x3F28): page0,
            ram("lv_maf_trim"): w(rng.getrandbits(16) & ~rng.choice((0x80, 0x80, 0))),
            ram("v_maf_trim"): w(rng.getrandbits(16)), ram("fac_maf_trim"): b(rng.getrandbits(8)),
            ram("state_maf_trim"): b(rng.getrandbits(8)),
            "cal": {cal("c_v_maf_trim_nom"): w(nom), cal("c_fac_maf_trim_min"): b(fmin),
                    cal("c_fac_maf_trim_max"): b(fmax),
                    cal("lc_rst_maf_trim"): b(rng.choice((0, 0, 0, 1, 2)))}}


def state(rng):
    f = rng.getrandbits(16)
    v = {"P6": rng.getrandbits(16), "PW0": rng.getrandbits(16), "PW1": rng.getrandbits(16),
         "PW3": rng.getrandbits(16), "PP0": rng.getrandbits(16), "PP1": rng.getrandbits(16),
         ram("lv_maf_trim"): w(rng.getrandbits(16) | rng.choice((0x100, 0x100, 0x100, 0))),
         ram("ivvthpwm_frq"): w(rng.choice((f, f, rng.randint(0, 4), 5, rng.randint(5, 0x16D), 0x16D, 0x16E, rng.randint(0x16E, 0xFFFF)))),
         ram("ivvt_hpwm_frq_z"): w(f),
         ram("p_ivvt_cam_m"): w(rng.choice((0xCADA, 0xCADA, rng.getrandbits(16)))),
         "cal": {cal(n): b(rng.getrandbits(8)) for n in ("c_min_pwm_isa", "c_max_pwm_isa", "c_min_pwm_ocv",
                                                          "c_max_pwm_ocv", "c_min_pwm_cps", "c_max_pwm_cps")}}
    for n in ("state_out_req", "state_out_act", "state_out_diag", "state_out_fault", "lv_ecu_stat", "lv_im_p6_p4",
              "lv_cdn_diag_maf_dif_ch_int", "lv_conf_mis", "td_bas", "isapwm_isa", "ivvt_hpwm_div",
              "ivvt_hpwm_cmp_hold", "ivvt_hpwm_cmp", "ivvt_in_1_struct_hpwm_ivvt_ivvtpwm", "cps_pwm_base",
              "cps_pwm_cmp", "cppwm_cps", "maf_pwm_base", "maf_pwm_cmp", "lv_err_maf_tps_ratio_2",
              "imob_pwm_base", "imob_pwm_cmp", "lv_fmy_imob"):
        v[ram(n)] = w(rng.getrandbits(16))
    for n in ("inh_iv_as", "inh_iv_mis", "msk_cyl_igc_off", "imob_inj_cut", "msk_inj_cyl_ok", "div_out_cps_diag",
              "div_out_fan_diag", "ivvt_hpwm_rdy", "ivvt_hpwm_rng", "hld_adj_ivvt_in_1", "lv_sched_diag_inh"):
        v[ram(n)] = b(rng.choice((0, 0, rng.getrandbits(8))))
    return v


TESTS = [Case("NVM_Restore_s632", nvm, returns=(), runs=3000),
         Case("NVM_Save_s632", nvm, returns=(), runs=300, ram_mask=[(0xE7A4, 0xE7A6)],
              watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"), "XOR_ROUTINE")),
         Case("Calc_MAF_Trim_EOL", eol, returns=(), runs=6000),
         Case("Calc_MAF_Trim_State", state, returns=("P6", "PW0", "PW1", "PW3"), runs=15000,
              watch=("CTL_IGN_OUTPUT_CC6", "SET_IGN_OUTPUT_CC6"))]
