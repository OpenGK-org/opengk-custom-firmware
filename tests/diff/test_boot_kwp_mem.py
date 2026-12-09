"""bsw/boot_kwp_mem.c against the assembly it replaced (bootloader.a66).

The request in RAM at 0C600H (kwp_req_ptr), the response at 0C700H
(kwp_buf_base), bl_mode_status_flags random (bit 5: page 0's tables or the
application's; bit 7: the RAM routine's result), the NRC and the memory
request (0E7C8H on) random but for the address width (0E7D2H: 1-8; a
1-byte address is in page 0 past the vectors, a 2-byte one in RAM, a wider one has zeros before its last 4 bytes)
and the security byte's pointer (0E7D4H: at 0C5F8H, random; above 0E800H
it read each image's own memory), the message length mostly what the
service expects.

1AH: page 0's pointers (272H, 276H) and the application's (0A044CH,
0A0450H) patched to a record table in RAM at 0C400H (records of a length,
an id and digit bytes, then FFH) and its address table at 0C4C0H (linear
addresses of random bytes at 0C500H on); the option 80H, 81H, a record's
id or random. 23H/3DH: the address in RAM (0C000H-0C7FFH), the
application's flash or random, never page 0 or the bootloader (they differ
between the images); the region tables are the images' own (page 0's at
490H/4D4H, the application's), the range check (assembly) runs. 3DH's
format 80H: the session 0, 5 or random, the three routines it calls return
at once and are watched (with the exec words and magic at 0E7A0H-0E7BFH). Compared: RAM (the response, the request's
pointers and counts, the NRC, the exec words).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "410d4f1"       # last commit with the assembly version

REQ, OUT = 0xC600, 0xC700
TBL, ADDRS, DATA = 0xC400, 0xC4C0, 0xC500
SEC = 0xC5F8        # the security byte the range check reads (through 0E7D4H)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def common(rng):
    v = {0xFD0A: w(rng.getrandbits(16)),
         0xE550: w(REQ), 0xE552: w(OUT), 0xE546: w(rng.getrandbits(16)),
         0xE661: bytes([rng.getrandbits(8)]),
         0xE7C8: bytes(rng.getrandbits(8) for _ in range(10)),
         0xE7D2: bytes([rng.choice((1, 2, 3, 3, 3, 4, rng.randrange(5, 9)))]),
         0xE7D4: w(SEC), SEC: bytes([rng.getrandbits(8)]),
         0xE7D6: w(0xE661),
         OUT: bytes(rng.getrandbits(8) for _ in range(0x100))}
    return v


def records(rng):
    """a record table: (length, id, digits...) ... FFH; the digits' low
    nibbles small, so the copies stay short"""
    out, ids = bytearray(), []
    for _ in range(rng.choice((0, 1, 2, 3, 5))):
        n = rng.choice((2, 3, 4, 5, 6))
        rid = rng.getrandbits(8)
        if rid == 0xFF:
            rid = 0x80
        ids.append(rid)
        out += bytes([n, rid]) + bytes(rng.getrandbits(8) & 0xF3 for _ in range(max(n - 2, 0)))
    out += b"\xff"
    return bytes(out), ids


def ecuid(rng):
    v = common(rng)
    tbl, ids = records(rng)
    v[TBL] = tbl + bytes(rng.getrandbits(8) for _ in range(8))
    v[ADDRS] = b"".join((DATA + 0x10 * k).to_bytes(4, "little") for k in range(8))
    v[DATA] = bytes(rng.getrandbits(8) for _ in range(0x100))
    for p in (("linear", 0x272), 0xA044C):
        v[p] = TBL.to_bytes(4, "little")
    for p in (("linear", 0x276), 0xA0450):
        v[p] = ADDRS.to_bytes(4, "little")
    opt = rng.choice([0x80, 0x81, rng.getrandbits(8)] + ids)
    v[REQ] = bytes([opt]) + bytes(rng.getrandbits(8) for _ in range(0x3F))
    v[0xE548] = w(rng.choice((2, 2, 2, 2, 1, 3, rng.getrandbits(16))))
    return v


def address(rng, write, size):
    """reads: RAM below 0C800H or the calibration (090000H-09FDFFH), with
    random bits above the 21 the range check keeps (the rest of the space
    below 200000H mirrors the flash, the bootloader too, or isn't RAM; page
    0 and the bootloader differ between the images, and so can the
    application's code, the references being built by an older compiler); a 1-byte address:
    page 0 from 2CH to 1FFH (its vectors and pointers differ), a 2-byte one:
    RAM. Writes: RAM below 0C400H, or above 0FFFFFH"""
    if write:
        return rng.choice((0xC000 + rng.getrandbits(10), 0x100000 + rng.getrandbits(20)))
    if size == 1:                   # page 0: past the vectors (0AH-2BH differ), below 200H
        return rng.randrange(0x2C, 0x100)
    if size == 2:
        return 0xC000 + rng.getrandbits(11)
    a = rng.choice((0xC000 + rng.getrandbits(11), 0x90000 + rng.randrange(0xFE00)))
    return a | rng.choice((0, 0, 0x100000, rng.getrandbits(3) << 21))  # 100000H: no region


def mem(rng, write):
    v = common(rng)
    size = v[0xE7D2][0]
    a = address(rng, write, size)
    n = rng.choice((0, 1, 2, 8, 16, rng.getrandbits(8)))
    if size == 1 and not write:
        n = min(n, 0x200 - a)
    k = min(size, 4)
    ab = (a & ((1 << (8 * k)) - 1)).to_bytes(4, "big")[4 - k:]
    if write and rng.random() < 0.4:            # data format 80H (the RAM routine), or others
        ab = bytes([ab[0] & 0x1F | rng.choice((0x80, 0x80, 0xA0, 0xC0, 0xE0, 0x60))]) + ab[1:]
    ab = bytes(size - k) + ab                   # a wider one: the check keeps the last 4
    req = ab + bytes([n]) + bytes(rng.getrandbits(8) for _ in range(0x60))
    v[REQ] = req[:0xC0]
    if write:
        v[0xE548] = w(n + 5 if rng.random() < 0.85 else rng.getrandbits(16))
        v[0xE7C5] = bytes([rng.choice((0, 5, 5, rng.getrandbits(8)))])
        v[0xE7BC] = bytes(rng.getrandbits(8) for _ in range(4))
        v[0xE7A0] = bytes(rng.getrandbits(8) for _ in range(8))
    else:
        v[0xE548] = w(size + 2 if rng.random() < 0.85 else rng.getrandbits(16))
    return v


def rd(rng):
    return mem(rng, False)


def wr(rng):
    return mem(rng, True)


EXEC = ("RESET_ADCIC_4DA", "Elevated_Write_Routine", "CC26INT_IMOB_RESET")
ARMED = (0xE7A0, 0x20)  # the exec words (0E7A0H-0E7A7H) and magic (0E7BCH-0E7BFH) between
TESTS = [Case("KWP_BL_SID_1A_ReadEcuIdentification", ecuid, returns=(), runs=1500),
         Case("KWP_BL_SID_23_ReadMemoryByAddress", rd, returns=(), runs=1500),
         Case("KWP_BL_SID_3D_WriteMemoryByAddress", wr, returns=(), runs=1500,
              watch=tuple((n,) + ARMED for n in EXEC), stubs=EXEC)]
