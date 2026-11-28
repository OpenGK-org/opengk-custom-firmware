"""Harness self-check: the saturating-add runtime against itself (REF = HEAD).

Becomes the real check for asw/rt/rt_sat once it is rewritten in C: then REF
is the commit before the rewrite.
"""
from difftest import Case

REF = "HEAD"


def two_words(rng):
    return {"R12": rng.getrandbits(16), "R13": rng.getrandbits(16)}


TESTS = [
    Case("Sat_Add_S16", two_words, returns=("R4",)),
    Case("Sat_Add_U16", two_words, returns=("R4",)),
    Case("Sat_Add_S32", lambda rng: {r: rng.getrandbits(16) for r in ("R12", "R13", "R14", "R15")},
         returns=("R4", "R5")),
]
