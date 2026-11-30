"""asw/sys/sys_div.c against the assembly it replaced (asw/sys/sys_div.a66).

Most inputs are built from a quotient and a remainder rather than drawn at
random, so that every edge each function tests comes up often: quotients
at the 16-bit (and 15-bit, 8-bit) limits and just past them, remainders of
0, exactly half the divisor (the rounding tie), one either side of it and
divisor - 1, divisors of 0 and 1, and the signs of both operands. The rest
are random words. Div_Ratio_U8_Sat returns a byte; its callers read RL4 only.
"""
from difftest import Case

REF = "7afb81f"     # last commit with the assembly version

EDGES = (0, 1, 2, 3, 0x7F, 0x80, 0xFF, 0x100, 0x7FFE, 0x7FFF, 0x8000, 0x8001,
         0xFFFE, 0xFFFF)


def word(rng):
    r = rng.random()
    if r < 0.2:
        return rng.choice(EDGES)
    if r < 0.4:
        return rng.getrandbits(rng.randint(1, 15))
    return rng.getrandbits(16)


def quotient(rng, limit=0xFFFF):
    """a quotient near the limit, 0, or anywhere"""
    r = rng.random()
    if r < 0.4:
        return max(0, limit + rng.randint(-3, 1))
    if r < 0.5:
        return rng.randint(0, 3)
    return rng.randint(0, limit)


def remainder(rng, d):
    """0, d - 1, around d / 2, or anything below d"""
    if d == 0:
        return 0
    c = rng.choice((0, d - 1, d // 2, (d - 1) // 2, (d + 1) // 2, d // 2 + 1, None, None))
    if c is None or c >= d or c < 0:
        return rng.randrange(d)
    return c


def u32_by_u16(rng, limit=0xFFFF):
    """(n, d): mostly n = q * d + r, else random; d = 0 sometimes"""
    if rng.random() < 0.08:
        return rng.getrandbits(32), 0
    if rng.random() < 0.25:
        return rng.getrandbits(32), word(rng)
    d = word(rng) or 1
    q = quotient(rng, limit) + rng.choice((0, 0, 0, 1))      # sometimes one past it
    n = q * d + remainder(rng, d)
    return n & 0xFFFFFFFF, d


def q16(limit):
    """(a, b) for a * 10000H / b: a below b mostly, the quotient near limit"""
    def gen(rng):
        if rng.random() < 0.3:
            return {"R12": word(rng), "R13": word(rng)}
        q = quotient(rng, limit) + rng.choice((0, 0, 1))
        b = word(rng) or 1
        a = ((q * b + remainder(rng, b)) >> 16) & 0xFFFF
        # the b that brings a's quotient closest to q
        if q and rng.random() < 0.5:
            b = min(0xFFFF, max(1, (a << 16) // q + rng.randint(-1, 1)))
        return {"R12": a, "R13": b}
    return gen


def signed(gen):
    """the same, with a negated half of the time"""
    def g(rng):
        v = gen(rng)
        if rng.random() < 0.5:
            v["R12"] = -v["R12"] & 0xFFFF
        return v
    return g


def div_u32(rng):
    n, d = u32_by_u16(rng)
    return {"R12": n & 0xFFFF, "R13": n >> 16, "R14": d}


def mul_div(rng):
    """a * b / c"""
    a, b = word(rng), word(rng)
    p = a * b
    if rng.random() < 0.2:
        c = word(rng)
    else:
        q = quotient(rng) + rng.choice((0, 0, 1))
        c = min(0xFFFF, p // q + rng.randint(-1, 1)) if q else word(rng)
    return {"R12": a, "R13": b, "R14": max(0, c)}


def mul_div32(rng):
    """a * b / (d:c): d = 0 a quarter of the time, else divisors that leave
    the quotient small, near a power of two, or right at a * b / q"""
    a, b = word(rng), word(rng)
    p = a * b
    r = rng.random()
    if r < 0.25:
        dv = rng.getrandbits(16)
    elif r < 0.6 and p:
        q = rng.choice((1, 2, 3, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF, rng.randint(1, 0xFFFF)))
        dv = max(1, p // q + rng.randint(-2, 2))
    elif r < 0.8:
        dv = rng.getrandbits(rng.randint(17, 32))
    else:
        dv = rng.getrandbits(32)
    dv &= 0xFFFFFFFF
    return {"R12": a, "R13": b, "R14": dv & 0xFFFF, "R15": dv >> 16}


def div_s32(rng):
    """signed (hi:lo) / d: quotients at and past -8000h..7FFFh, remainders at
    the tie, both signs"""
    if rng.random() < 0.2:
        x, d = rng.getrandbits(32), word(rng)
    else:
        d = (word(rng) or 1) * rng.choice((1, -1))
        if d < -0x8000:
            d = -0x8000
        q = quotient(rng, 0x8000) + rng.choice((0, 0, 1))
        q *= rng.choice((1, -1))
        r = remainder(rng, abs(d))
        x = q * d
        x += r if x >= 0 else -r
        if rng.random() < 0.1:
            x, r = -x, 0
        x &= 0xFFFFFFFF
    return {"R12": x & 0xFFFF, "R13": x >> 16, "R14": d & 0xFFFF}


def div_s16(rng):
    """signed a / unsigned b, b = 0 sometimes, remainders at the tie"""
    if rng.random() < 0.1:
        return {"R12": word(rng), "R13": 0}
    if rng.random() < 0.3:
        return {"R12": word(rng), "R13": word(rng)}
    b = word(rng) or 1
    m = min(0x8000, quotient(rng, 0x8000 // b) * b + remainder(rng, b))
    a = -m if rng.random() < 0.5 else min(m, 0x7FFF)
    return {"R12": a & 0xFFFF, "R13": b}


W, B = ("R4",), ("RL4",)
N = 3000

TESTS = [
    Case("MulDiv_U16", mul_div32, returns=W, runs=N),
    Case("Div_Q16_Round", signed(q16(0x7FFF)), returns=W, runs=N),
    Case("Div_S32_S16_Round", div_s32, returns=W, runs=N),
    Case("Div_Frac_U16_Q16", q16(0xFFFF), returns=W, runs=N),
    Case("multipied_r12_r13_UGT_r14_rets_r4", mul_div, returns=W, runs=N),
    Case("Div_S16_Round_Sat", div_s16, returns=W, runs=N),
    Case("Div_Ratio_U8_Sat", q16(0xFF80), returns=B, runs=N),
    Case("Div_U32_U16_Round", div_u32, returns=W, runs=N),
]
