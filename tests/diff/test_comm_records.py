"""asw/comm/comm_records.c against the assembly it replaced (the record
services of comm_m01_2.a66).

Each function (far), the DTC and freeze-frame routines as they are; the
length in RL4. KWP_ReadRecord_Fmt2: the request in RAM, its PID one of
the freeze frame's or random, frame 0 in most runs, R13 random (passed
on to Get_DTC_Record_2, which returns it when kwp_dtc_mem_sel is neither 0 nor
1), the frame stored (obd_sf bit 4) or not, its fields random, its DTC
0FFH or within the calibrated ones, as are the ids of the second fault
memory's index list (kwp_dtc_mem_sel 1). KWP_ReadRecord_Single: mode 3, 7 or
random (R13's high byte random in some runs), the fault memory's ids
within the calibrated DTCs and their records' status and trip counter
around the conditions. KWP_OBD_ClearDiagInfo: the flags random, the fault memory clear's ring index
and fault count in range (see test_comm_nrc).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e8f11c9"

REQ = 0xE300
PIDS = (0x00, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x1F,
        0x20, 0x2E, 0x2F, 0x33, 0x40, 0x42, 0x43, 0x44, 0x45, 0x46)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def common(rng):
    return {ram("lv_conf_mis"): w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0x10, 0))),
            ram("kwp_dtc_mem_sel"): b(rng.choice((0, 1, 2, rng.getrandbits(8)))),
            ram("conf_cp"): b(rng.choice((0, 1))), ram("conf_diagcp"): b(rng.choice((0, 1)))}


def fmt2(rng):
    v = common(rng)
    pid = rng.choice(PIDS + (rng.getrandbits(8),))
    v.update({"R12": REQ, "R13": rng.getrandbits(16),
              REQ: bytes((pid, rng.choice((0, 0, 0, 1)))) + bytes(rng.getrandbits(8) for _ in range(6)),
              ram("obd_sf"): w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0))),
              0xD676: bytes(rng.getrandbits(8) for _ in range(0x22)),
              ram("obd_ff_mon_id"): b(rng.choice((0xFF, rng.randint(0, 0x65), rng.randint(0, 0x65)))),
              ram("obd_ff_iga"): b(rng.choice((0x16, 0x17, 0x18, rng.getrandbits(8)))),
              ram("obd_ff_lamb_sp"): w(rng.choice((0x7FF, 0x800, rng.getrandbits(16)))),
              # kwp_dtc_mem_sel 1: the DTC by the second fault memory's index list (0CE8DH, an id every
              # 2 bytes), within the calibrated DTCs as well
              0xCE8D: bytes(rng.randint(0, 0x65) if j % 2 == 0 else rng.getrandbits(8) for j in range(0xCC))})
    return v


def single(rng):
    v = common(rng)
    ids = [rng.randint(0, 0x65) for _ in range(6)]
    v.update({"R12": REQ, "R13": rng.choice((3, 3, 7, 7, 0, rng.getrandbits(8))) |
              (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0),
              ram("fmy_f_anz"): b(rng.randint(0, 5)), 0xC3DB: bytes(ids)})
    for i in ids:
        r = bytearray(rng.getrandbits(8) for _ in range(3))
        r[0] = rng.getrandbits(8) & ~rng.choice((0, 4, 8, 12))
        r[2] = rng.choice((0, 1, 2, 3, 4, rng.getrandbits(8)))
        v[0xD0DA + 14 * i] = bytes(r)
    return v


def clear(rng):
    v = common(rng)
    v.update({ram("lv_ecu_stat"): w(rng.getrandbits(16)), ram("lv_cdn_diag_maf_dif_ch_int"): w(rng.getrandbits(16)),
              # the fault memory clear reaches DiagCP_Acq_Dtp and Calc_Fmy_Count, which need these in range
              ram("idx_cp_prs_ring"): b(rng.randrange(16)), ram("fmy_f_anz"): b(rng.randrange(6))})
    return v


TESTS = [Case("KWP_ReadRecord_Fmt2", fmt2, returns=("RL4",), runs=8000),
         Case("KWP_ReadRecord_Single", single, returns=("RL4",), runs=6000),
         Case("KWP_OBD_ClearDiagInfo", clear, returns=("RL4",), runs=500)]
