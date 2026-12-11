"""asw/comm/comm_local.c against the assembly it replaced (comm_local.a66).

KWP_SID21_ReadDataByLocalId: the request (at 0E55AH) a served identifier,
F0H or random, its length 2 mostly; F0H's definition (0E666H on) by
identifier (records of the served ones, lengths and offsets within their
descriptors mostly) or by memory (addresses of 1-4 bytes whose low word
is calibration or RAM: the reads see the same bytes in both images), its
count 0-4, the buffer's limit short in some runs.
KWP_SID2C_DynamicallyDefineLocalId: the request at 0E558H + 0-3, F0H
mostly, the clear (length 3, 04H), records by identifier or by memory
chained (positions contiguous) mostly, the length a multiple of the
record's or not, a definition present in some runs; the range check runs
in the bootloader as it is (its NRC pointer at 0E7D6H to kwp_nrc, its
security bits' pointer at 0E7D4H to secacc_unlocked_bits, the
region table's page at 0A28FCH as the original has it).
KWP_SID3B_WriteDataByLocalId: identifier 90H or random, lv_ecu_stat random,
the length 13H mostly; the block write as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "d4c04d0"

RX, BUF, DEF = 0xE558, 0xE300, 0xE666
LIDS = (0x01, 0x02, 0x03, 0x04, 0x05, 0x08, 0x80, 0x90, 0x91)
# near addresses both images read alike: the calibration (DPP0, DPP2), the
# pinned page 28H and the RAM (not the stacks, 0F200H-0F37FH)
SAFE = ((0x0000, 0x4000), (0x8000, 0xC000), (0xC000, 0xD800), (0xE000, 0xE540), (0xF380, 0xFD00))


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def safe(rng):
    lo, hi = rng.choice(SAFE)
    return rng.randrange(lo, hi)


def addr(rng, size):
    a = (rng.getrandbits(16) << 16 | safe(rng)) & ((1 << 8 * size) - 1)
    return a.to_bytes(size, "big")


def common(rng):
    return {ram("kwp_nrc"): b(rng.getrandbits(8)), ram("kwp_lid_len"): b(rng.getrandbits(8)),
            ram("kwp_lid_desc_ptr"): w(rng.getrandbits(16)), ram("kwp_comms_flags"): w(rng.getrandbits(16)),
            ram("kwp_buf_base"): w(BUF), ram("bl_mem_p_nrc"): w(0xE661),
            # the security bits the range check reads through 0E7D4H: in RAM
            ram("bl_mem_p_unlocked"): w(0xE65D), ram("secacc_unlocked_bits"): b(rng.getrandbits(8)),
            ram("bl_addr_size"): b(rng.choice((1, 2, 3, 4))), ram("kwp_record_fmt"): b(rng.getrandbits(8)),
            # the region table's page and count as the original has them (the reference
            # commit still built 2AH there, from a word misread as a code pointer)
            0xA28FC: bytes((0x28, 0x00, 0x0C, 0x00))}


def sid21(rng):
    v = common(rng)
    size = v[ram("bl_addr_size")][0]
    fmt = rng.choice((1, 1, 3, 3, rng.getrandbits(8)))
    d = bytearray(rng.getrandbits(8) for _ in range(0x40))     # 0E666H on
    d[2] = fmt
    p = 4                                                         # the first record's length
    for _ in range(4):
        if fmt == 3:
            rec = bytes([rng.choice((0, 1, 2, 4, 8))]) + addr(rng, size)
            d[p:p + len(rec)] = rec
            p += 3 + size
        else:
            d[p:p + 3] = bytes((rng.choice((0, 1, 2, 3, 6)), rng.choice(LIDS + (rng.getrandbits(8),)),
                                rng.choice((1, 1, 2, 3))))
            p += 5
    v.update({ram("kwp_req_ptr"): w(RX + 2), RX + 2: bytes([rng.choice(LIDS + (0xF0,) * 6 + (rng.getrandbits(8),))]),
              ram("kwp_msg_len"): w(rng.choice((2, 2, 2, 2, 1, 3))), DEF: bytes(d),
              ram("kwp_dyndef_len"): w(rng.choice((0, 5, 5, 5))), ram("kwp_dyndef_count"): b(rng.randint(0, 4)),
              ram("kwp_buf_limit"): w(rng.choice((rng.randint(0, 20), 0x100)))})
    return v


def sid2c(rng):
    v = common(rng)
    size = v[ram("bl_addr_size")][0]
    k = rng.randint(0, 3)
    mode = rng.choice((1, 1, 3, 3, rng.getrandbits(8)))
    rs = 5 if mode == 1 else size + 3
    n = rng.randint(1, 4)
    body = bytearray()
    pos = rng.choice((1, 1, 0, 2))
    for _ in range(n):
        ln = rng.choice((1, 1, 2, 3, 0))
        if mode == 1:
            rec = bytes((mode, pos, ln, rng.choice(LIDS + (rng.getrandbits(8),)), rng.choice((1, 1, 2, 0, 0x30))))
        else:
            rec = bytes((rng.choice((mode, mode, mode, 1)), pos, ln)) + addr(rng, size)
            rec = rec[:rs] + bytes(max(0, rs - len(rec)))
        if rng.random() < 0.1:
            rec = bytes(rng.getrandbits(8) for _ in range(rs))
        body += rec
        pos = (pos + ln + rng.choice((0, 0, 0, 0, 1))) & 0xFF
    req = bytes([0xF0 if rng.random() < 0.9 else rng.getrandbits(8)]) + body
    length = 2 + len(body) + rng.choice((0, 0, 0, 0, 1, -1))
    if rng.random() < 0.1:
        req, length = bytes((0xF0, rng.choice((4, 4, 1)))), 3
    if rng.random() < 0.05:
        length = rng.choice((0, 1, 2))
    v.update({ram("kwp_req_ptr"): w(RX + k), RX: bytes(rng.getrandbits(8) for _ in range(k)) + req,
              ram("kwp_msg_len"): w(length), ram("kwp_dyndef_len"): w(rng.choice((0, 0, 0, 5))),
              ram("kwp_dyndef_count"): b(rng.getrandbits(8)), DEF: bytes(rng.getrandbits(8) for _ in range(0x30))})
    return v


def sid3b(rng):
    v = common(rng)
    v.update({ram("kwp_req_ptr"): w(RX + 2),
              RX + 2: bytes([rng.choice((0x90, 0x90, 0x90, rng.getrandbits(8)))]) +
              bytes(rng.getrandbits(8) for _ in range(0x14)),
              ram("lv_ecu_stat"): w(rng.getrandbits(16)), ram("kwp_msg_len"): w(rng.choice((0x13, 0x13, 0x12, 2)))})
    return v


TESTS = [Case("KWP_SID21_ReadDataByLocalId", sid21, returns=(), runs=8000),
         Case("KWP_SID2C_DynamicallyDefineLocalId", sid2c, returns=(), runs=8000),
         Case("KWP_SID3B_WriteDataByLocalId", sid3b, returns=(), runs=2000)]
