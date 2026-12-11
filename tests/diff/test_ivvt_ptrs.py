"""asw/ivvt/ivvt_ptrs.c against the assembly it replaced (ivvt_ptrs.a66).

p_ivvt_cam_m points at 0CADAH (the structure ivvt_cam_3.a66 sets up, whose
pointers IVVT_Set_RamPtrs sets first) or at another structure in RAM whose
pointers point into RAM. R12 points at a pointer to a byte in RAM, or is
the caller's own 4778H (a constant in page 28H, through DPP1).
"""
from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

P_CAM_M = 0xCBEE
OTHER = 0xC600      # another structure
SRC = 0xC700        # where R12 points: a pointer to the byte


def ram_ptr(rng, even=True):
    a = rng.randrange(0xC800, 0xD700)
    return a & ~1 if even else a


def structure(rng):
    if rng.random() < 0.5:
        return {P_CAM_M: 0xCADA}
    words = [rng.getrandbits(16) for _ in range(0x24 // 2)]
    words[0x08 // 2] = ram_ptr(rng, False)
    words[0x10 // 2] = ram_ptr(rng)
    data = b"".join(w.to_bytes(2, "little") for w in words)
    return {P_CAM_M: OTHER, OTHER: data}


def set_ptrs(rng):
    v = structure(rng)
    if rng.random() < 0.3:
        v["R12"] = 0x4778
    else:
        v["R12"] = SRC
        v[SRC] = ram_ptr(rng, False)
    return v


def reset(rng):
    return {P_CAM_M: rng.choice((0xCADA, OTHER))}


TESTS = [
    Case("IVVT_Set_RamPtrs", set_ptrs, returns=(), runs=2000),
    Case("Reset_Cam_Ad_IVVT", reset, returns=(), runs=500),
]
