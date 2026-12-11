"""asw/comm/comm_readiness.c against the assembly it replaced (comm_readiness.a66).

Each function (far). Reset_OBD_Readiness_Group and OBD_Readiness_Grp1:
the RAM random, the callees as they are. Clear_Fault_Slot and
Get_DTC_StatusBits: the id 0-65H (the calibration's descriptors and
group table decide the path) or 58H, or 1FH with its
descriptor patched to reach group 6 (no calibrated DTC does); R12's
high byte random in some runs; the freeze frame's id the same in some.
OBD_Readiness_Grp2: obd_sf bits 4/6 in all combinations, the TCU's
status, the frame's control bits, the sensor's flags, temperature and
voltage around their limits. OBD_Readiness_Grp3: obd_sf bit 13, the
counter 0FEH/0FFH or random. Clear_Rdy_Entry: an entry in the group lists.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "50d7b3e"     # last commit with the assembly version
DESC_1F = 0xA14D8


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=16):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def dtc_id(rng):
    # the descriptors are 66H (522EH-5AF1H): a larger id reads the tables
    # after them, whose code offsets differ between the images
    i = rng.choice((rng.randint(0, 0x65), rng.randint(0, 0x65), 0x58, 0))
    return i | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0)


def slot(rng):
    i = dtc_id(rng)
    v = {"R12": i}
    if rng.random() < 0.3:
        v[ram("obd_ff_mon_id")] = b(i)
    if rng.random() < 0.1:
        # group 6's DTC (1FH) flagged as grouped: its descriptor in the code
        # flash (522EH + 22 * 1FH through DPP1) with bit 6 set
        v["R12"] = 0x1F
        v[DESC_1F] = b(0x51)
    return v


def grp2(rng):
    c = {}
    t, u = rng.getrandbits(16), rng.getrandbits(16)
    lo = rng.getrandbits(16)
    hi = rng.choice((lo, lo + 1, rng.getrandbits(16)))
    c[cal("c_temp_min_ls_up")] = w(near(rng, t))
    c[cal("c_vls_afr_min_diag")] = w(near(rng, lo))
    c[cal("c_vls_afl_max_diag")] = w(hi)
    u = rng.choice((lo, lo - 1, hi, hi - 1, u))
    return {"R12": dtc_id(rng),
            ram("obd_sf"): w(rng.getrandbits(16) & ~rng.choice((0x50, 0x50, 0x10, 0x40, 0))),
            ram("can_tcu_obd_status"): b(rng.getrandbits(8)),
            ram("obd_ff_ctl"): b(rng.getrandbits(8) | rng.choice((0x40, 0))),
            ram("lv_inh_int_puc_1"): w(rng.getrandbits(16) & ~rng.choice((2, 2, 0))),
            ram("lv_lam_lim_1_err"): w(rng.getrandbits(16)),
            ram("teg_dyn"): w(t), ram("lam_bank_1_ls_up_vls_up"): w(u),
            ram("maf_max_cor"): w(rng.choice((0x100, 1, rng.getrandbits(16) | 1))),
            "cal": c}


def grp3(rng):
    return {ram("obd_sf"): w(rng.getrandbits(16)),
            ram("ready_dc_ctr"): b(rng.choice((0xFF, 0xFE, rng.getrandbits(8))))}


def entry(rng):
    return {"R12": rng.choice((0xD69A, 0xD6BA, 0xD6DA, 0xD6FA)) + 8 * rng.randint(0, 3)}


TESTS = [Case("Reset_OBD_Readiness_Group", returns=(), runs=100),
         Case("Clear_Fault_Slot", slot, returns=(), runs=3000),
         Case("OBD_Readiness_Grp1", returns=(), runs=100),
         Case("Get_DTC_StatusBits", slot, returns=("RL4",), runs=3000),
         Case("OBD_Readiness_Grp2", grp2, returns=(), runs=6000),
         Case("OBD_Readiness_Grp3", grp3, returns=(), runs=1000),
         Case("Clear_Rdy_Entry", entry, returns=(), runs=200)]
