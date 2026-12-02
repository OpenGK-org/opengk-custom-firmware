"""asw/rt/rt_sat.c against the assembly it replaced (asw/rt/rt_sat.a66).

Arguments are random words, biased towards the edges each function tests:
sums that just overflow or just don't, byte arguments extended the way the
callers extend them (and not), interpolation endpoints that are equal or one
apart, and fractions 0, 1, 7FFFh, 8000h and FFFFh. The "8-bit" functions
return a byte; their callers read RL4 only.
"""
from difftest import Case

REF = "c5d961e"     # last commit with the assembly version

EDGES = (0, 1, 2, 0x7E, 0x7F, 0x80, 0x81, 0xFE, 0xFF, 0x100, 0x101, 0x7FFE, 0x7FFF,
         0x8000, 0x8001, 0xFFFE, 0xFFFF)


def word(rng):
    r = rng.random()
    if r < 0.2:
        return rng.choice(EDGES)
    if r < 0.3:
        return (-rng.choice(EDGES)) & 0xFFFF
    return rng.getrandbits(16)


def pair(rng):
    """a, b; a third of the time b is a's complement +- a little, so the sum is
    right at a carry or overflow edge."""
    a = word(rng)
    if rng.random() < 0.33:
        edge = rng.choice((0x10000, 0x8000, 0x7FFF + 1))
        b = (edge - a + rng.randint(-2, 2)) & 0xFFFF
    else:
        b = word(rng)
    return a, b


def two_words(rng):
    a, b = pair(rng)
    return {"R12": a, "R13": b}


def three_words(rng):
    a, b = pair(rng)
    c = word(rng) if rng.random() < 0.5 else (0x10000 - ((a + b) & 0xFFFF) + rng.randint(-2, 2)) & 0xFFFF
    return {"R12": a, "R13": b, "R14": c}


def two_bytes(signed):
    def gen(rng):
        if rng.random() < 0.2:          # not extended: the whole words count
            return two_words(rng)
        a, b = rng.getrandbits(8), rng.getrandbits(8)
        if rng.random() < 0.3:
            b = ((0x80 if signed else 0x100) - a + rng.randint(-2, 2)) & 0xFF
        ext = (lambda x: x - 0x100 & 0xFFFF if x & 0x80 else x) if signed else (lambda x: x)
        return {"R12": ext(a), "R13": ext(b)}
    return gen


def clamp_args(rng):
    # signed words around 0..1FFh, and random ones
    if rng.random() < 0.6:
        return {"R12": rng.randint(-300, 600) & 0xFFFF, "R13": rng.randint(-300, 300) & 0xFFFF}
    return two_words(rng)


def dwords(rng):
    a_hi, b_hi = pair(rng)
    out = {"R12": word(rng), "R13": a_hi, "R14": word(rng), "R15": b_hi}
    if rng.random() < 0.2:              # low words that carry into the edge
        out["R14"] = (0x10000 - out["R12"] + rng.randint(-1, 1)) & 0xFFFF
    return out


def frac(rng):
    return rng.choice((0, 1, 0x7FFF, 0x8000, 0xFFFF)) if rng.random() < 0.25 else rng.getrandbits(16)


def interp16(rng):
    x0 = word(rng)
    r = rng.random()
    x1 = (x0 + rng.randint(-2, 2)) & 0xFFFF if r < 0.3 else word(rng)
    return {"R12": x0, "R13": x1, "R14": frac(rng)}


def interp32(rng):
    hi = word(rng)
    y1 = (hi + rng.randint(-2, 2)) & 0xFFFF if rng.random() < 0.4 else word(rng)
    return {"R12": word(rng), "R13": hi, "R14": y1, "R15": frac(rng)}


W, D, B = ("R4",), ("R4", "R5"), ("RL4",)
N = 3000

TESTS = [
    Case("Sat_Add_S32", dwords, returns=D, runs=N),
    Case("Sat_Add_S16", two_words, returns=W, runs=N),
    Case("Sat_Add_S8", two_bytes(True), returns=B, runs=N),
    Case("Sat_Add_S16_v2", two_words, returns=W, runs=N),
    Case("Add_Clamp_U8", clamp_args, returns=B, runs=N),
    Case("Sat_Add3_U16", three_words, returns=W, runs=N),
    Case("Sat_Add_U8", two_bytes(False), returns=B, runs=N),
    Case("Add_r12_r13_Return_r4", two_words, returns=W, runs=N, new_func="Sat_Add_U16_FFFF"),
    Case("Sat_Add_U32", dwords, returns=D, runs=N),
    Case("Sat_Add_U16", two_words, returns=W, runs=N),
    Case("Interp_U16", interp16, returns=W, runs=N),
    Case("Interp_S16", interp16, returns=W, runs=N),
    Case("Interp_Lin_U32", interp32, returns=D, runs=N),
    Case("Interp_Lin_S32", interp32, returns=D, runs=N),
]
