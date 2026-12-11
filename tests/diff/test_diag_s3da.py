"""asw/diag/diag_s3da.c against the assembly it replaced (diag_s3da.a66).

NVM_Restore_s3da: the NVM block at 0E000H (page 3; nvm_blk_off's offset with
or without the page bits), its 98h bytes from 3DAH with their checksum at
472H right in most runs, lv_ecu_stat bit 2 and c_clr_fmy_backup 0 in most.
Diag_VS_Plaus: fmy_f_anz 0-5, the fault memory's ids below 60h (the
harness), the shadow table's slots 0-9 (a permutation in most runs) with
ids from the fault memory, FFh or random, the records' age words around
each other; R12/R13 random.
Reads past 0D7FFH (the bootloader's code mirrored there) see the same random
bytes in both images (_syms.mirror).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal, mirror                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "0e636ac"     # last commit with the assembly version

BLK = 0xE000


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    v = mirror(rng)
    v.update({ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~(4 if rng.random() < 0.8 else 0)),
         ram("fmy_f_anz"): b(rng.randint(0, 5)),
         "R12": rng.getrandbits(16), "R13": rng.getrandbits(16),
         "cal": {cal("c_clr_fmy_backup"): b(rng.choice((0, 0, 0, 1)))}})
    data = bytes(rng.getrandbits(8) for _ in range(0x98))
    v[BLK + 0x3DA] = data
    v[BLK + 0x472] = w(crc(data) if rng.random() < 0.8 else rng.getrandbits(16))
    # the fault memory (5 ids) and the shadow table
    fm = [rng.randrange(0x60) for _ in range(5)]
    v[0xC3DB] = bytes(fm)
    slots = list(range(10))
    rng.shuffle(slots)
    tab = bytearray()
    for i in range(10):
        s = slots[i] if rng.random() < 0.9 else rng.getrandbits(8)
        tab += bytes([s, rng.choice((rng.choice(fm), 0xFF, rng.getrandbits(8)))])
    v[0xCE8C] = bytes(tab)
    # the ages: the shadow records' (+8/+9 of 0CE00H + 14 * slot) and the
    # fault memory records' (0D0D8H + 14 * id) near each other
    base = rng.getrandbits(15)
    shadow = bytearray(rng.getrandbits(8) for _ in range(140))
    for i in range(10):
        shadow[14 * i + 8:14 * i + 10] = ((base + rng.randint(-50, 50)) & 0xFFFF).to_bytes(2, "big")
    v[0xCE00] = bytes(shadow)
    for f in set(fm):
        v[0xD0D8 + 14 * f] = ((base + rng.randint(-50, 50)) & 0xFFFF).to_bytes(2, "big")
    return v


TESTS = [Case("NVM_Restore_s3da", inputs, returns=(), runs=1500),
         Case("Diag_VS_Plaus", inputs, returns=(), runs=6000)]
