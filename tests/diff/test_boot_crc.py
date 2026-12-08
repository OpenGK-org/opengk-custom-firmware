"""bsw/boot_crc.c against the assembly it replaced (bootloader.a66).

calculate_crc16_checksum: one byte from RAM or calibration (the same in both
images; code differs between them) into a CRC word in RAM, the three the
bootloader keeps (0C17AH-0C17EH) or another.

BL_Crc_Verify_Step, its caller in the assembly: the boot, ECU and calibration
checks' block tables (page 0 at 3EECH, 0A0010H, 097EE2H) and their initial
values all point at calibration, so both images walk the same bytes; the
checks' state (the flags at 0E7B6H, each check's cursor, block index and CRC)
is random within those blocks, often at a block's end.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "0c7695d"     # last commit with the assembly version

CRCS = (0xC17A, 0xC17C, 0xC17E)


def lin(a):
    return (a & 0xFFFF).to_bytes(2, "little") + (a >> 16).to_bytes(2, "little")


def crc_inputs(rng):
    if rng.random() < 0.5:
        a = rng.randrange(0xC000, 0xD800)
        mem = {a: bytes([rng.getrandbits(8)])}
    else:
        a = rng.randrange(0x90000, 0xA0000)
        mem = {}
    crc = rng.choice(CRCS) if rng.random() < 0.7 else rng.randrange(0xC000, 0xD7FE, 2)
    if crc <= a < crc + 2 or (a < 0x10000 and crc == a - 1):
        crc = 0xC17A if not 0xC17A <= a < 0xC17C else 0xC17E
    mem[crc] = rng.getrandbits(16).to_bytes(2, "little")
    mem.update({"R12": a & 0xFFFF, "R13": a >> 16, "R14": crc})
    return mem


def blocks(rng):
    """1-3 blocks of 1-24 bytes in calibration: [(start, end inclusive)]"""
    out = []
    for _ in range(rng.randint(1, 3)):
        s = rng.randrange(0x90000, 0x9F000)
        out.append((s, s + rng.randrange(0, 24)))
    return out


def step_inputs(rng):
    boot, ecu, cal = blocks(rng), blocks(rng), blocks(rng)
    tab = lambda bl: b"".join(lin(s) + lin(e) for s, e in bl)            # noqa: E731
    flags = rng.getrandbits(16)
    if rng.random() < 0.7:          # one check under way or starting, the others idle
        flags = rng.choice((0x0800, 0x1000, 0x0040, 0x0080, 0x0002, 0x0004)) | (rng.getrandbits(16) & 0xC000)
    mem = {
        ("linear", 0x3EEC): rng.getrandbits(16).to_bytes(2, "little") + bytes([len(boot), 0xFF]) + tab(boot),
        ("linear", 0x3FE6): rng.getrandbits(16).to_bytes(2, "little"),
        "cal": {0xA0010: rng.getrandbits(16).to_bytes(2, "little") + bytes([len(ecu), 0xFF]) + tab(ecu),
                0xA0496: lin(rng.randrange(0x90000, 0x9FFFE)),
                0x97EE2: bytes([len(cal), 0xFF]) + tab(cal),
                0x97EFE: rng.choice((b"\x00\x00", b"\xff\xff")),
                0xA04BA: lin(rng.randrange(0x90000, 0x9FFFE))},
        0xE7B6: flags.to_bytes(2, "little"),
    }
    for cur, blk, bl in ((0xC184, 0xC18F, boot), (0xC180, 0xC190, ecu), (0xC188, 0xC191, cal)):
        k = rng.randrange(len(bl))
        s, e = bl[k]
        mem[cur] = lin(rng.choice((s, e, e + 1, rng.randint(s, e + 1))))
        mem[blk] = bytes([k])
    for c in CRCS:
        mem[c] = rng.getrandbits(16).to_bytes(2, "little")
    return mem


TESTS = [Case("calculate_crc16_checksum", crc_inputs, returns=(), runs=4000),
         Case("BL_Crc_Verify_Step", step_inputs, returns=(), runs=4000)]
