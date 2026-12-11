"""Part of asw/imob/imob_fmy.c against imob_smartra_3.a66, which it came from.

The send request 0-13 or random (both bit ranges and their edges), the
cipher state and smartra_out random (the clock bit decides it), the frame
bytes at 0C298H random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "855c02e"     # last commit with this in imob_smartra_3.a66


def inputs(rng):
    # the challenge and key pointers at RAM (random, they may point into
    # the stacks, which differ between the images)
    return {ram("smartra_send_req"): bytes([rng.choice(tuple(range(14)) + (rng.getrandbits(8),))]),
            ram("smartra_out"): bytes([rng.choice((0, 1, 1, rng.getrandbits(8)))]),
            ram("p_cipher_key"): (0xE200).to_bytes(2, "little"), ram("p_cipher_chal"): (0xE210).to_bytes(2, "little")}


TESTS = [Case("SMARTRA_Cipher_Step", inputs, returns=(), runs=3000)]
