"""custom/boost_estimate.c against the assembly it replaced (custom/boost_estimate.a66).

The inputs are biased so every exit is taken: each guard (RPM, the six diagnostic
flags, slope, ambient pressure, MAF 0 and saturated, the offset carry, the
quotient overflow) fails in some runs, and the full calculation runs in the
others, with boost above, at and below ambient.
"""
from difftest import Case

REF = "3893d34"     # last commit with the assembly version

N_C93C, MAF_KGH_MES, AMP, EFF_VOL_OFS, EFF_VOL_SLOP = 0xC93C, 0xCC20, 0xCC8A, 0xF7E0, 0xF7E2
FLAGS_FD7A, FLAGS_FD43 = 0xFD7A, 0xFD43       # MAF/TIA errors (FD7A, FD7B), MAF detections (FD43)
FLAG_BITS = [(FLAGS_FD7A, 0, 0x04), (FLAGS_FD7A, 0, 0x08), (FLAGS_FD43, 0, 0x08),
             (FLAGS_FD43, 0, 0x10), (FLAGS_FD7A, 1, 0x04), (FLAGS_FD7A, 1, 0x08)]


def word(rng, special=(0, 1, 0xFFFE, 0xFFFF)):
    return rng.choice(special) if rng.random() < 0.15 else rng.getrandbits(16)


def inputs(rng):
    # flags: usually clear; otherwise one of the six tested bits, or random noise in the
    # bits nobody tests
    fd7a, fd43 = bytearray(2), bytearray(1)
    r = rng.random()
    if r < 0.15:
        addr, off, bit = rng.choice(FLAG_BITS)
        (fd7a if addr == FLAGS_FD7A else fd43)[off] |= bit
    elif r < 0.3:
        fd7a[0] = rng.getrandbits(8) & ~0x0C
        fd7a[1] = rng.getrandbits(8) & ~0x0C
        fd43[0] = rng.getrandbits(8) & ~0x18

    slope = word(rng) if rng.random() < 0.2 else rng.randint(0x0100, 0x4000)
    maf = word(rng) if rng.random() < 0.2 else rng.randint(0, 0x3000)
    ofs = word(rng) if rng.random() < 0.2 else rng.randint(0, 0x800)
    if rng.random() < 0.03:
        ofs = (0xFFFF - maf) & 0xFFFF   # flow + offset exactly 0xFFFF: saturated, rejected
    # ambient around the estimate, so boost lands on both sides of zero
    est = (((maf + ofs) & 0xFFFF) * 2048 + slope // 2) // max(slope, 1)
    amp = word(rng) if rng.random() < 0.2 else max(0, min(0xFFFF, est + rng.randint(-3000, 3000)))
    if rng.random() < 0.05:
        amp = est & 0xFFFF               # exactly ambient: zero boost
    return {
        N_C93C: word(rng),
        MAF_KGH_MES: maf, AMP: amp, EFF_VOL_OFS: ofs, EFF_VOL_SLOP: slope,
        FLAGS_FD7A: bytes(fd7a), FLAGS_FD43: bytes(fd43),
    }


TESTS = [
    Case("OGK_EstimateBoost", inputs, returns=(), runs=5000),
]
