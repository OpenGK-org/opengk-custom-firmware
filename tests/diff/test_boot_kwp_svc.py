"""bsw/boot_kwp_svc.c against the assembly it replaced (bootloader.a66).

The request (kwp_req_ptr at the receive buffer 0E559H, its first byte 0, 1,
2, 80H or random), its length 0-3 or random, the flag words random, the
format byte 28H, 29H or random, the programming session state 0, 5 or
random. ECUReset with kwp_comms_flags bit 13 clear: set, it resets the CPU
(SRST) and doesn't return to the harness.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "1adca50"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def request(rng):
    return {0xE550: w(0xE559), 0xE559: bytes([rng.choice((0, 1, 2, 0x80, rng.getrandbits(8)))]) +
            bytes(rng.getrandbits(8) for _ in range(3)),
            0xE548: w(rng.choice((0, 1, 2, 2, 3, rng.getrandbits(16)))),
            0xFD00: w(rng.getrandbits(16)), 0xFD02: w(rng.getrandbits(16)), 0xFD04: w(rng.getrandbits(16)),
            0xFD0A: w(rng.getrandbits(16)),
            0xE662: bytes([rng.choice((0x28, 0x29, rng.getrandbits(8)))]),
            0xE7C5: bytes([rng.choice((0, 5, 0, 5, rng.getrandbits(8)))])}


def reset(rng):
    v = request(rng)
    v[0xFD00] = w(rng.getrandbits(16) & ~0x2000)
    return v


TESTS = [Case("KWP_BL_SID_81_StartCommunication", request, returns=(), runs=300),
         Case("KWP_BL_SID_3E_TesterPresent", request, returns=(), runs=1500),
         Case("KWP_BL_SID_28_29_CommunicationControl", request, returns=(), runs=1500),
         Case("KWP_BL_SID_11_ECUReset", reset, returns=(), runs=2000)]
