"""bsw/boot_kwp_resp.c against the assembly it replaced (bootloader.a66).

The KWP flag words (0FD00H-0FD04H) random; the timing counter 0, around
0FFEEH or random; the response buffer (kwp_buf_base) at the receive buffer or
in RAM; the PCI byte, the state timer, the request's format byte, the code
and the length (0-3FH, 40H or random) random; the session for the table
2, 3 or random, its high word 0 in most runs. The negative response is
bsw.KWP_Build_NegResponse in the reference's symbols (the application has
one too), BL_KWP_Build_NegResponse in the C.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "2eaa81b"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def state(rng):
    return {0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)), 0xFD04: w(rng.getrandbits(16)),
            0xE54A: w(rng.choice((0, 1, 0xFFED, 0xFFEE, 0xFFEF, 0xFFFF, rng.getrandbits(16)))),
            0xE552: w(rng.choice((0xE559, 0xE559, rng.randrange(0xC000, 0xD7F0)))),
            0xE76A: bytes([rng.getrandbits(8)]), 0xE76C: bytes([rng.getrandbits(8)]),
            0xE662: bytes([rng.getrandbits(8)]), 0xE661: bytes([rng.getrandbits(8)]),
            0xE548: w(rng.choice((0, 1, 0x3F, 0x40, 0x41, 0xFF, rng.getrandbits(16))))}


def session(rng):
    v = state(rng)
    v["R12"] = rng.choice((2, 3, 2, 3, rng.getrandbits(16)))
    v["R13"] = rng.choice((0, 0, 0, rng.getrandbits(16)))
    return v


TESTS = [Case("KWP_RxBuf_Reset_ClrFd04", state, returns=(), runs=200),
         Case("KWP_RxBuf_Reset_ClrFd02", state, returns=(), runs=200),
         Case("KWP_P2Timer_Tick", state, returns=(), runs=1000),
         Case("bsw.KWP_Build_NegResponse", state, new_func="BL_KWP_Build_NegResponse", returns=(), runs=1000),
         Case("KWP_Build_PosResponse", state, returns=(), runs=1500),
         Case("KWP_SelectServiceTable", session, returns=("R4", "R5"), runs=500)]
