"""asw/ivvt/ivvt_ram.c against the assembly it replaced (ivvt_ram.a66).

p_ivvt_cam_m points at 0CADAH (whose pointers the functions set first) or
at another structure in RAM whose table pointer (word 0C0H) and variable
pointer (word 8) point into RAM; sometimes the table overlaps the
structure (with 0CADAH, the table pointer is set too: random RAM could
point it into the stacks). The temperature axis and the adaptation limits are random
calibration; R12 of Set_Idx_Cam_Ad points at a pointer to a RAM byte.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "1e521a8"     # last commit with the assembly version

P_CAM_M = ram("p_ivvt_cam_m")
P_CAM_S = ram("p_ivvt_cam_s")
OTHER = 0xC600      # another structure
SRC = 0xC700


def ram_ptr(rng, even=True):
    a = rng.randrange(0xC800, 0xD700)
    return a & ~1 if even else a


def structure(rng):
    v = {P_CAM_S: rng.choice((0xCBCA, 0xC900, rng.randrange(0xC800, 0xD700)))}
    if rng.random() < 0.4:
        v[P_CAM_M] = 0xCADA
        # its table pointer (set only by IVVT_Set_RamPtr_1/2) away from the stacks
        v[0xCADA + 0xC0] = ram_ptr(rng)
        return v
    words = [rng.choice((0, 1, 0x8000, rng.getrandbits(16))) for _ in range(0xCE // 2)]
    words[0x08 // 2] = ram_ptr(rng, False)
    words[0xC0 // 2] = OTHER + 0x10 if rng.random() < 0.2 else ram_ptr(rng)
    v[P_CAM_M] = OTHER
    v[OTHER] = b"".join(w.to_bytes(2, "little") for w in words)
    for o in (0xC2, 0xC3, 0xC4):
        v[OTHER + o] = bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))])
    return v


def state(rng):
    v = structure(rng)
    v[ram("state_ivvt")] = rng.choice((2, 2, 2, 0, 0x102, rng.getrandbits(16)))
    lo, hi = sorted(rng.getrandbits(16) for _ in range(2))
    v["cal"] = {cal("c_ivvthpwm_ad_min"): lo.to_bytes(2, "little"),
                cal("c_ivvthpwm_ad_max"): hi.to_bytes(2, "little")}
    return v


def idx(rng):
    v = structure(rng)
    v["R12"] = SRC
    v[SRC] = ram_ptr(rng, False)
    return v


TESTS = [
    Case("IVVT_Set_RamPtr_1", structure, returns=(), runs=500),
    Case("IVVT_Set_RamPtr_2", structure, returns=(), runs=200),
    Case("IVVT_CamAd_State", state, returns=(), runs=3000),
    Case("Set_Idx_Cam_Ad", idx, returns=(), runs=2000),
    Case("Nop_b4872", structure, returns=(), runs=20),
]
