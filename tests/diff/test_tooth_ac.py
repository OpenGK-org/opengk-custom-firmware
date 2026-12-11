"""asw/tooth/tooth_ac.c against the assembly it replaced (tooth_ac.a66).

The flag words random (each tested bit either way about half the time,
lv_conf_mis bit 13 mostly set); state_acc_dly 0, 1, 2 or random; the
request delay (t_accin_dly, AccInDelay_SetIfLonger in C) around the new
delays so both its results occur; speed, engine speed, start time and
altitude around their limits (set in calibration). The NVM block in RAM
at 0D400H for the byte at 640H.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "7f5fd0b"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def flags(rng, on=(), p=0.85):
    x = rng.getrandbits(16)
    for n in on:
        x = x | 1 << n if rng.random() < p else x & ~(1 << n)
    return w(x)


def inputs(rng):
    c = {n: rng.getrandbits(8) for n in ("c_accin_dly_1", "c_accin_dly_6", "c_accin_vs_max",
                                         "c_n_accin_off", "c_tps_grd_accin_off", "c_vs_accin_off")}
    cw = {n: rng.getrandbits(16) for n in ("c_acin_dly_4", "c_amp_ad_accin_dly_4")}
    cw["c_t_accin_off_dly"] = rng.choice((0, rng.getrandbits(16)))
    near8 = lambda n: b(c[n] + rng.randint(-1, 1) if rng.random() < 0.7 else rng.getrandbits(8))  # noqa: E731
    v = {ram("nvm_blk_off"): w(BLK & 0x3FFF), ram("nvm_blk_pag"): w(3),
         BLK + 0x640: b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
         ram("lv_conf_mis"): flags(rng, (13,)),
         ram("state_acc_dly"): b(rng.choice((0, 0, 1, 2, 2, rng.getrandbits(8)))),
         ram("t_accin_dly"): w(rng.choice((0, c["c_accin_dly_1"], c["c_accin_dly_6"], rng.getrandbits(16)))),
         ram("t_accin_off_dly"): w(rng.choice((0, 0, rng.getrandbits(16)))),
         ram("vs"): near8(rng.choice(("c_accin_vs_max", "c_vs_accin_off"))),
         ram("n_32"): near8("c_n_accin_off"), ram("tps_grd_abs"): near8("c_tps_grd_accin_off"),
         ram("t_ast"): w(rng.choice((cw["c_acin_dly_4"] + rng.randint(-1, 1), rng.getrandbits(16)))),
         ram("amp_ad"): w(rng.choice((cw["c_amp_ad_accin_dly_4"] + rng.randint(-1, 1), rng.getrandbits(16)))),
         "cal": {**{cal(n): b(x) for n, x in c.items()}, **{cal(n): w(x) for n, x in cw.items()}}}
    for n in ("lv_ecu_stat", "lv_im_acin", "lv_im_p8_p7", "lv_act_aj", "lv_crk_tooth_err", "lv_asr_req",
              "state_out_fault", "lv_cdn_diag_maf_dif_ch_int", "lv_pl", "lv_cam_err", "lv_ct"):
        v[ram(n)] = w(rng.getrandbits(16))
    return v


TESTS = [Case("Restore_Conf_AC", inputs, returns=(), runs=500),
         Case("NVM_Save_s640", inputs, returns=(), runs=200, watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)),
         Case("AcComp_AccIn_Ctl", inputs, returns=(), runs=8000),
         Case("AcComp_AccIn_Alt", inputs, returns=(), runs=3000),
         Case("AcComp_AccIn_VS", inputs, returns=(), runs=3000),
         Case("AcComp_AccIn_OffDelay", inputs, returns=(), runs=3000)]
