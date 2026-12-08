"""bsw/boot_kwp_dl.c against the assembly it replaced (bootloader.a66).

The request in RAM at 0C600H (kwp_req_ptr), random; the session
(bl_prog_session_state 0, 5 or random), the message length mostly what the
service expects, bl_mode_status_flags random (bit 5: in the bootloader,
bit 7: the write's result), the NRC, the exec words and magic random. The
elevated write returns at once and is watched (R12-R15 and the bytes it
would write; the magic it sees in a second watch), so nothing is written;
the download's set-up, the precondition check and the target's
classification run. 36H/the block write: the programming state 2 or
random, the download's substate 0-2, the target one the classification
accepts (bank 9, banks 0AH-0FH, page 0's 3E00H on) or random, the block
short, the remaining size about it or random. 34H: the target likewise,
the set-up's conditions (bit 5, state 2, substate 0) mostly met. The
level flag's check after the write isn't covered (the write is stubbed). The level flag: page 0's two
bytes (3E00H, 3FBEH) or one in RAM, 0 or FFH.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "f950926"       # last commit with the assembly version

REQ = 0xC600
FLAG = 0xC5F0       # a level flag in RAM
WR = "Elevated_Write_Routine_Wrapper"


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def common(rng):
    return {0xFD0A: w(rng.getrandbits(16)),
            0xE550: w(REQ), 0xE552: w(0xC700), 0xE546: w(rng.getrandbits(16)),
            0xE661: bytes([rng.choice((0, 0x12, 0x79, rng.getrandbits(8)))]),
            0xE7C5: bytes([rng.choice((0, 5, 5, 0, rng.getrandbits(8)))]),
            0xE65C: bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))]),
            0xE7A0: bytes(rng.getrandbits(8) for _ in range(0x20)),     # exec words .. magic
            REQ: bytes(rng.getrandbits(8) for _ in range(0x40))}


def level(rng):
    v = common(rng)
    lo = rng.choice((0x3E00, 0x3FBE, FLAG))
    v[FLAG] = bytes([rng.choice((0, 0xFF, rng.getrandbits(8)))])
    v.update({"R12": lo, "R13": 0})
    return v


def target(rng):
    """a bank and offset the classification accepts (bank 9 below 0FFF0H:
    driver state 2; banks 0AH-0FH from 10H: 1; page 0's 3E00H on), or random"""
    return rng.choice(((9, rng.randrange(0, 0xFFC0)), (rng.randrange(0x0A, 0x10), rng.randrange(0x10, 0xFFC0)),
                       (rng.randrange(0x0A, 0x0F), rng.randrange(0xFFC0, 0x10000)),     # into the next bank
                       (0, rng.randrange(0x3E00, 0x4000)), (rng.getrandbits(5), rng.getrandbits(16))))


def request(rng):
    v = common(rng)
    size = rng.choice((1, 2, 3, rng.getrandbits(8)))
    v[0xE7D2] = bytes([size])
    v[0xE548] = w(size + 5 if rng.random() < 0.85 else rng.getrandbits(16))
    r = bytearray(v[REQ])
    bank, off = target(rng)
    n = rng.choice((1, 0x40, 0x100, rng.getrandbits(24)))
    r[0] = bank | rng.choice((0x80, 0x00, 0x80, 0x00, 0x20, 0xA0, 0xE0))
    r[1:3] = off.to_bytes(2, "big")
    r[3] = rng.choice((0, 0, 0, rng.getrandbits(8)))
    r[4:7] = n.to_bytes(3, "big")
    v[REQ] = bytes(r)
    v[0xFD0A] = w(rng.getrandbits(16) | rng.choice((0x20, 0x20, 0)))
    v[0xE7AE] = bytes(rng.getrandbits(8) for _ in range(8))
    v[0xE7C1] = bytes([rng.choice((2, 2, 1, rng.getrandbits(8)))])
    v[0xE7C4] = bytes([rng.choice((0, 0, 1, 2, rng.getrandbits(8)))])
    v[0xC18D] = bytes([rng.choice((0, 1, 2, rng.getrandbits(8)))])
    return v


def block(rng):
    v = common(rng)
    bank, off = target(rng)
    n = rng.choice((1, 2, 8, 0x20, rng.getrandbits(6)))
    size = rng.choice((n, n + 1, n - 1, n + 0x40, rng.getrandbits(24)))
    v.update({0xE548: w(n + 1 if rng.random() < 0.9 else rng.getrandbits(8)),  # the written bytes stay below 0D800H
              0xE7AE: w(off) + bytes([bank, rng.choice((0, 0, 0, rng.getrandbits(8)))]),  # the classification reads bank and counter as a word
              0xE7B2: (size & 0xFFFFFFFF).to_bytes(4, "little"),
              0xE7C1: bytes([rng.choice((2, 2, 2, 0, rng.getrandbits(8)))]),
              0xE7C4: bytes([rng.choice((0, 1, 1, 2, rng.getrandbits(8)))]),
              0xC18D: bytes([rng.choice((1, 2, 1, 2, rng.getrandbits(8)))])})
    return v


def direct(rng):
    v = block(rng)
    v.update({"R12": REQ, "R13": rng.choice((1, 8, 0x20, rng.getrandbits(8)))})
    return v


def local(rng):
    v = common(rng)
    want = {0x8A: 0x0C, 0x8B: 6, 0x90: 0x13, 0x98: 0x0C, 0x99: 6, 0xFA: 6}
    rid = rng.choice(list(want) + [rng.getrandbits(8)])
    v[REQ] = bytes([rid]) + v[REQ][1:]
    v[0xE548] = w(want.get(rid, 6) if rng.random() < 0.85 else rng.getrandbits(16))
    return v


WATCH = dict(watch=((WR, "R12", "R15"), (WR, 0xE7BC, 4)), stubs=(WR,))
TESTS = [Case("BL_Routine_ProgramLevelFlag", level, returns=(), runs=1000, **WATCH),
         Case("KWP_BL_SID_34_RequestDownload", request, returns=(), runs=1500, **WATCH),
         Case("BL_Program_TransferBlock", direct, returns=("RL4",), runs=1500, near=True, **WATCH),
         Case("KWP_BL_SID_36_TransferData", block, returns=(), runs=1500, **WATCH),
         Case("KWP_BL_SID_3B_WriteDataByLocalId", local, returns=(), runs=1500, **WATCH)]
