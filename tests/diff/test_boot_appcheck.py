"""bsw/boot_appcheck.c against the assembly it replaced (bootloader.a66).

The two marks (0A0000H, 09FFF0H): right, erased, one word of either, or
random. The triple-stored blocks: three copies in RAM (0C100H on) or in
calibration (93000H on), all equal, one or two differing in a byte, or
random; their length's low byte 1-20 under a random high byte; the copy in
RAM at 0C400H. The mirror compare: 20H bytes at 0C200H with the second half
equal, one byte off or random; the count's low byte 0-16 under a random high
byte; the mask random. The loader: the page-0 block (3FE8H) and the blocks
the application's pointers (0A049AH, 0A04BEH) name, in calibration, or the
pointers erased; the blocks agreeing with the next one's start (the mirror
compare) in most runs; masks random. All near; the header checks keep R15.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "c54edf4"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def lin(a):
    return w(a) + w(a >> 16)


def mark(rng, right):
    lo, hi = right
    return rng.choice((w(lo) + w(hi), w(lo) + w(hi), b"\xff" * 4, w(lo) + b"\xff\xff",
                       b"\xff\xff" + w(hi), w(rng.getrandbits(16)) + w(hi), bytes(rng.getrandbits(8) for _ in range(4))))


def marks(rng):
    return {"cal": {0xA0000: mark(rng, (0x4890, 0x4224)), 0x9FFF0: mark(rng, (0x2442, 0x9048))}}


def triple(rng, n, data=None):
    data = data or bytes(rng.getrandbits(8) for _ in range(n))
    copies = [bytearray(data) for _ in range(3)]
    kind = rng.choice(("same", "same", "one", "one", "two", "random"))
    if kind == "one":
        c = copies[rng.randrange(3)]
        c[rng.randrange(n)] ^= 1 << rng.randrange(8)
    elif kind == "two":
        for c in rng.sample(copies, 2):
            c[rng.randrange(n)] ^= 1 << rng.randrange(8)
    elif kind == "random":
        copies = [bytearray(rng.getrandbits(8) for _ in range(n)) for _ in range(3)]
    return b"".join(bytes(c) for c in copies)


def read_triple(rng):
    n = rng.randint(1, 20)
    blob = triple(rng, n)
    v = {"R14": 0xC400, "R15": rng.getrandbits(8) << 8 | n}
    if rng.random() < 0.5:
        src = rng.randrange(0xC100, 0xC140)
        v[src] = blob
    else:
        src = rng.randrange(0x93000, 0x93100)
        v["cal"] = {src: blob}
    v["R12"], v["R13"] = src & 0xFFFF, src >> 16
    return v


def compare(rng):
    a = bytes(rng.getrandbits(8) for _ in range(16))
    b = bytearray(a)
    kind = rng.choice(("same", "one", "random"))
    if kind == "one":
        b[rng.randrange(16)] ^= 0xFF
    elif kind == "random":
        b = bytearray(rng.getrandbits(8) for _ in range(16))
    return {0xC200: a + bytes(b), "R12": 0xC200, "R13": rng.getrandbits(8) << 8 | rng.randint(0, 16),
            "R14": rng.choice((0xFFFF, 0, rng.getrandbits(16)))}


def loader(rng):
    p1 = rng.randrange(0x94000, 0x94100)
    p2 = rng.randrange(0x95000, 0x95100)
    # the copies in RAM: block 0's mirror (0C010H) is block 1's first 8 bytes,
    # block 1's (0C020H) block 2's first 12; equal in most runs
    d0 = bytes(rng.getrandbits(8) for _ in range(8))
    d1 = (d0 if rng.random() < 0.7 else bytes(rng.getrandbits(8) for _ in range(8))) + \
        bytes(rng.getrandbits(8) for _ in range(4))
    d2 = (d1 if rng.random() < 0.7 else bytes(rng.getrandbits(8) for _ in range(12))) + \
        bytes(rng.getrandbits(8) for _ in range(4))
    cal = {0xA049A: lin(p1) if rng.random() < 0.85 else b"\xff" * 4,
           0xA04BE: lin(p2) if rng.random() < 0.85 else b"\xff" * 4,
           p1: triple(rng, 0x0C, d1), p2: triple(rng, 0x10, d2)}
    v = {("linear", 0x3FE8): triple(rng, 8, d0), "cal": cal,
         "R12": rng.choice((0xFE00, 0xFFFF, rng.getrandbits(16))),
         "R13": rng.choice((0xFCC0, 0xFFFF, rng.getrandbits(16)))}
    return v


TESTS = [Case("Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4", marks, returns=("RL4",),
              preserves=("R15",), near=True, runs=300),
         Case("BL_check_app_signature_09fff0", marks, returns=("RL4",), preserves=("R15",), near=True, runs=300),
         Case("BL_read_triple_redundant_block", read_triple, returns=("RL4",), near=True, runs=3000),
         Case("BL_compare_block_mirror_masked", compare, returns=("RL4",), near=True, runs=2000),
         Case("BL_load_verify_redundant_blocks", loader, returns=("RL4",), near=True, runs=3000)]
