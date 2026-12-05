"""asw/exec_ccp.c against the assembly it was split from (exec.a66).

CCP_Validate_Program: the image at 088000H (the bootloader's flash in the
image, patched): its length the regions' sum (902) in most runs, FFFFH or
random in others, its CRC (xor_routine over the bytes from 088004H)
right in most runs; the bytes random; the regions (0E1B6H-0E53BH)
random before.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "f34544b"

N = 902                     # the regions' lengths in the table at 4F7AH


def inputs(rng):
    data = bytes(rng.getrandbits(8) for _ in range(N))
    length = rng.choice((N, N, N, 0xFFFF, N + 1, rng.getrandbits(16)))
    c = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    return {0x88000: length.to_bytes(2, "little") + c.to_bytes(2, "little") + data,
            0xE1B6: bytes(rng.getrandbits(8) for _ in range(0x386))}


TESTS = [Case("CCP_Validate_Program", inputs, returns=(), runs=400)]
