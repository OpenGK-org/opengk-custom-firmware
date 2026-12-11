"""asw/comm/comm_obd.c against the assembly it replaced (comm_obd.a66).

Each function (far). OBD_Build_DTC_List: obd_rdy_cont bits 0/1, each
group list's counter (+5) and dtc_trip_mis 0, 3 or random, the grouped
DTCs' records (the table at 5AF8H: 1FH, 24H, 47H-4AH) with bit 4 or not,
the trip-done words random. Calc_TAst_OBD: the counters at and around
their limits, obd_sf bits 10-12/14/15 and lv_ecu_stat bit 9 in all
combinations. Restore_OBD_Stat: the NVM block (nvm_blk_off/f892) in RAM
(page 3, 0D400H), 0AH bytes at 1C2H and at 1CCH mostly their xor_routine
sum (see test_mem_cppwm). NVM_Save_s1c2: each elevated write's address,
length and data recorded, and the sum's xor_routine call; the recorded
source address (bl_exec_src_ptr) and the sum it points at compared.
Calc_Dist_DTC_Clr: p_vs_meas at a record in RAM whose +4 points at
the pulse count, the distance near its saturation, vs_fac not 0.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "8d96728"

BLK = 0xD400
IDS = (0x1F, 0x24, 0x47, 0x48, 0x49, 0x4A)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def lists(rng):
    v = {ram("obd_rdy_cont"): w(rng.getrandbits(16) | rng.choice((0, 1, 2, 3, 3))),
         ram("dtc_trip_mis"): b(rng.choice((0, 0, 3, rng.getrandbits(8))))}
    for base in (0xD69A, 0xD6BA, 0xD6DA, 0xD6FA):
        v[base] = bytes(rng.getrandbits(8) if j % 8 != 5 else rng.choice((0, 0, 0, 3, rng.getrandbits(8)))
                        for j in range(32 if base != 0xD6FA else 16))
    for i in IDS:
        v[0xD0DA + 14 * i] = b(rng.getrandbits(8) & ~rng.choice((0x10, 0x10, 0)))
    v[0xD70A] = bytes(rng.getrandbits(8) for _ in range(12))
    return v


def near_max(rng, bits=16):
    m = (1 << bits) - 1
    return rng.choice((m, m - 1, 0, rng.getrandbits(bits)))


def tast(rng):
    return {ram("lv_pl"): w(rng.getrandbits(16)), ram("t_ast_obd"): w(near_max(rng)),
            ram("div_t_dtc_clr"): b(rng.choice((0x3A, 0x3B, 0x3C, 0, rng.getrandbits(8)))),
            ram("t_dtc_clr"): w(near_max(rng)), ram("lv_ecu_stat"): w(rng.getrandbits(16) | rng.choice((0x200, 0x200, 0))),
            ram("obd_sf"): w(rng.getrandbits(16) | rng.choice((0x400, 0x400, 0))),
            ram("lv_t_act_mil_run"): b(rng.choice((1, 1, 0, rng.getrandbits(8)))),
            ram("div_t_act_mil"): b(rng.choice((0x3A, 0x3B, 0x3C, 0, rng.getrandbits(8)))),
            ram("t_act_mil"): w(near_max(rng))}


def nvm(rng):
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~rng.choice((4, 4, 0)))}
    data = bytes(rng.getrandbits(8) for _ in range(0x0A))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x1C2] = data + s.to_bytes(2, "little")
    return v


def dist(rng):
    p = rng.getrandbits(16)
    return {ram("lv_ecu_stat"): w(rng.getrandbits(16) | rng.choice((0x200, 0x200, 0))),
            ram("conf_vs"): b(rng.choice((0, 1, 2, 3))), ram("lv_maf_trim"): w(rng.getrandbits(16)),
            ram("p_vs_meas"): w(0xE300), 0xE304: w(0xE320), 0xE320: w(p),
            ram("vs_pulses_prev"): w(rng.choice((p, p - 1, p - 100, rng.getrandbits(16)))),
            ram("vs_fac"): w(rng.choice((1, 0x100, rng.getrandbits(16) | 1))),
            ram("dist_dtc_clr_lo"): w(near_max(rng)), ram("dist_dtc_clr_hi"): w(near_max(rng))}


def conf(rng):
    return {"cal": {cal("c_conf_kobd"): b(rng.choice((0, 1, 2))), cal("c_conf_kwp_io_vin"): b(rng.choice((0, 1, 2)))},
            ram("lv_pl"): w(rng.getrandbits(16)), ram("lv_maf_trim"): w(rng.getrandbits(16))}


def ctr(rng):
    return {ram("ctr_wup_dtc_clr"): b(rng.choice((0xFF, 0xFE, rng.getrandbits(8))))}


TESTS = [Case("Set_Conf_KWP_IO_VIN", conf, returns=(), runs=200),
         Case("Set_lv_pl", conf, returns=(), runs=200),
         Case("OBD_Build_DTC_List", lists, returns=(), runs=6000),
         Case("Reset_T_Ast_OBD", returns=(), runs=20),
         Case("Calc_TAst_OBD", tast, returns=(), runs=6000),
         Case("Restore_OBD_Stat", nvm, returns=(), runs=2000),
         Case("Reset_OBD_Stat", returns=(), runs=50),
         Case("NVM_Save_s1c2", nvm, returns=(), runs=300,
              watch=(("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"), "XOR_ROUTINE")),
         Case("Inc_Ctr_Wup_DTC_Clr", ctr, returns=(), runs=200),
         Case("Calc_Dist_DTC_Clr", dist, returns=(), runs=4000)]
