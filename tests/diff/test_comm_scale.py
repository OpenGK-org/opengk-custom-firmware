"""asw/comm/comm_scale.c against the assembly it replaced (comm_scale.a66
and the mode 09 part of comm_m01_2.a66).

KWP_OBD_Svc09_VehicleInfo (far): the request in RAM, its info type 0-8
(the even ones more often) or random, mode 01/09 on (lv_conf_mis bit 4)
in most runs, the VIN's source (lv_maf_trim bit 0), the calibration's
VIN and calibration id bytes, the in-use counters at 0C4D0H and their
count's inputs random; the length in RL4. The scalings (far): the fuel
system's carrier and state, a fuel trim, a temperature byte, the engine
speed around 3FFFH, a load; the result in RL4 (the callers read no more).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "07ed684"

REQ = 0xE300


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def svc(rng):
    t = rng.choice((0, 2, 4, 6, 8, 0, 2, 4, 6, 8, 1, 3, 9, rng.getrandbits(8)))
    c = {cal("c_kwp_io_vin_1"): bytes(rng.getrandbits(8) for _ in range(17))}
    v = {"R12": REQ, REQ: bytes([t]) + bytes(rng.getrandbits(8) for _ in range(3)),
         ram("lv_conf_mis"): w(rng.getrandbits(16) | rng.choice((0x10, 0x10, 0x10, 0))),
         ram("lv_maf_trim"): w(rng.getrandbits(16)), ram("diag_cdc0"): w(rng.getrandbits(16)), "cal": c}
    return v


def fuelsys(rng):
    return {"R12": rng.getrandbits(16), "R13": rng.choice((0, 1, 1, 2, rng.getrandbits(16)))}


def trim(rng):
    return {"R12": rng.choice((0, 0x8000, 0x7FFF, 0xFFFF, rng.getrandbits(16)))}


def temp(rng):
    return {"R12": rng.getrandbits(16)}


def rpm(rng):
    return {"R12": 0xE310, "R13": rng.choice((0x3FFF, 0x4000, 0x3FFE, 0, rng.getrandbits(16)))}


TESTS = [Case("KWP_OBD_Svc09_VehicleInfo", svc, returns=("RL4",), runs=6000),
         Case("OBD_Scale_FuelSys", fuelsys, returns=("RL4",), runs=1000),
         Case("OBD_Scale_FuelTrim", trim, returns=("RL4",), runs=1000),
         Case("OBD_Scale_Temp", temp, returns=("RL4",), runs=1000),
         Case("OBD_Scale_RPM", rpm, returns=(), runs=1000),
         Case("Tail_Div_Ratio_U8_Sat_89e", temp, returns=("RL4",), runs=1000)]
