"""asw/fmy.c against the assembly it replaced (fmy.a66).

The fault lists (0C3DBH, 0C441H) hold 0-5 distinct DTC ids (below 44h),
the second a permutation of the first (the deletion searches it); the
entries (0D0D0H + 14 id) random with their status bits in all
combinations and the warm-up counter 1, 2 or random. Find_Fmy_Slot gets a
stored code or another, R8 a stored slot. The NVM block (diag_f890/f892)
is in RAM (page 3, 0E000H) with a count (mostly 0-5, sometimes past 1Eh),
ids below 44h and mostly a valid xor_routine sum (see test_mem_cppwm).
The saves' recorded source address (bl_exec_src_ptr) is left out
(compiler issue 36). The routines called run as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "a0fb1f9"     # last commit with the assembly version

BLK = 0xE000


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def entry(rng):
    e = bytearray(rng.getrandbits(8) for _ in range(14))
    e[0] = rng.getrandbits(8) & ~rng.choice((0, 0x40))
    e[0x0A] = (rng.getrandbits(8) & ~0x38) | rng.choice((0x20, 0x20, 0x28, 0x30, 0, 0x08))
    e[3] = rng.choice((1, 1, 2, rng.getrandbits(8)))
    return bytes(e)


def inputs(rng, nmin=0):
    n = rng.randint(nmin, 5)
    ids = rng.sample(range(0x44), 30)
    perm = ids[:n]
    rng.shuffle(perm)
    v = {ram("fmy_f_anz"): b(n), ram("fmy_s_f_anz"): b(n), 0xC3DB: bytes(ids), 0xC441: bytes(perm + ids[n:]),
         ram("lv_pl"): w(rng.getrandbits(16) | (0x800 if rng.random() < 0.8 else 0)),
         ram("lv_conf_mis"): w(rng.getrandbits(16)), ram("can_fd58"): w(rng.getrandbits(16) & ~0x4000),
         ram("diag_f890"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("diag_f892"): w(3),
         "cal": {cal("c_conf_mil_fmy"): b(rng.randint(0, 5))}}
    for i in ids[:6]:
        v[0xD0D0 + 14 * i] = entry(rng)
    # the NVM copy: count, 30 ids, 30 entries, 3D4H/3D6H (210H..3D7H), the
    # sum at 3D8H
    cnt = rng.choice((0, 1, 3, 5, 5, 0x1F, rng.getrandbits(8)))
    blk = bytearray(rng.getrandbits(8) for _ in range(0x1C8))
    blk[0] = cnt
    blk[1:31] = bytes(rng.sample(range(0x44), 30))
    for k in range(30):
        blk[0x1F + 14 * k:0x1F + 14 * k + 14] = entry(rng)
    s = crc(bytes(blk)) if rng.random() < 0.8 else rng.getrandbits(16)
    v[BLK + 0x210] = bytes(blk) + w(s)
    return v


def find(rng):
    v = inputs(rng, 1)
    n = v[ram("fmy_f_anz")][0]
    ids = v[0xC3DB]
    v["R12"] = rng.choice((ids[rng.randrange(n)], ids[29])) | (rng.getrandbits(8) << 8 if rng.random() < 0.2 else 0)
    v["R8"] = rng.randrange(n) | (rng.getrandbits(8) << 8)
    return v


M = [(0xE7A4, 0xE7A6)]
W = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)
TESTS = [Case("Calc_Fmy_Count", inputs, returns=(), runs=4000),
         Case("Find_Fmy_Slot", find, returns=(), runs=3000),
         Case("Set_Conf_MIL_FMY", inputs, returns=(), runs=300),
         Case("NVM_Restore_s210", inputs, returns=(), runs=2000),
         Case("NVM_Save_s210", inputs, returns=(), runs=300, ram_mask=M, watch=W),
         Case("DTC_Capture_FreezeFrame", inputs, returns=(), runs=2000)]
