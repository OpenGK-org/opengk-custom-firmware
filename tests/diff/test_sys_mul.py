"""asw/sys/sys_mul.c against the assembly it replaced (asw/sys/sys_mul.a66).

The inputs are aimed at what each function tests: products just below and
above each saturation threshold (built as a, threshold / a), quotients at
the 15- and 16-bit limits, remainders at the rounding tie, operands equal
or one apart for the compares and ramps, shift counts 0..15 and past them,
and both signs of every signed operand. The rest are random words. The
functions whose callers read RL4 only (the assembly leaves RH4 undefined)
are compared on RL4.
"""
from difftest import Case

REF = "779641e"     # last commit with the assembly version

EDGES = (0, 1, 2, 3, 0x7F, 0x80, 0x81, 0xFF, 0x100, 0x1FF, 0x200, 0xFFF, 0x1000,
         0x7FFE, 0x7FFF, 0x8000, 0x8001, 0xFF7F, 0xFF80, 0xFE00, 0xF000, 0xFFFE, 0xFFFF)
M16, M32 = 0xFFFF, 0xFFFFFFFF


def word(rng):
    r = rng.random()
    if r < 0.25:
        return rng.choice(EDGES)
    if r < 0.45:
        return rng.getrandbits(rng.randint(1, 15))
    if r < 0.55:
        return -rng.getrandbits(rng.randint(1, 15)) & M16
    return rng.getrandbits(16)


def neg(rng, v, p=0.5):
    """v, or its two's complement"""
    return -v & M16 if rng.random() < p else v


def near(rng, v):
    return (v + rng.randint(-2, 2)) & M16


def prod_near(rng, thresholds, signed=False):
    """(a, b) with a * b at or next to one of the thresholds (magnitudes)"""
    t = rng.choice(thresholds)
    a = max(1, word(rng) & (0x7FFF if signed else M16))
    if rng.random() < 0.2:
        a = rng.choice((1, 2, 0x80, 0x100, 0x7FFF, 0x8000 if not signed else 0x7FFF))
    b = min(M16, max(0, t // a + rng.randint(-1, 1)))
    return a, b


def mul(thresholds, signed_a=False, signed_b=False):
    def gen(rng):
        if rng.random() < 0.3:
            a, b = word(rng), word(rng)
        else:
            a, b = prod_near(rng, thresholds, signed_a or signed_b)
            if rng.random() < 0.5:
                a, b = b, a
            if signed_a:
                a = neg(rng, min(a, 0x8000))
            if signed_b:
                b = neg(rng, min(b, 0x8000))
        return {"R12": a, "R13": b}
    return gen


def muldiv(signed_a=False, signed_b=False, signed_c=False):
    """a * b / c: quotients at the 15- and 16-bit limits, ties, c = 0"""
    def gen(rng):
        r = rng.random()
        if r < 0.1:
            a, b, c = word(rng), word(rng), 0
        elif r < 0.25:
            a, b, c = word(rng), word(rng), word(rng)
        elif r < 0.4:
            # a rounding tie: a * b = q * c + c / 2 with a = 1
            c = rng.randrange(2, 0x200, 2)
            q = rng.randint(0, M16 // c - 1)
            a, b = 1, q * c + c // 2
            if b > M16:
                a, b = 1, c // 2
            if rng.random() < 0.5:
                a, b = b, a
        else:
            a, b = max(1, word(rng) & 0x7FFF), max(1, word(rng) & 0x7FFF)
            q = rng.choice((0x7FFE, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x10000, rng.randint(1, M16)))
            c = max(1, min(M16, a * b // q + rng.randint(-1, 1)))
            if signed_c:
                c = min(c, 0x8000)
        if signed_a:
            a = neg(rng, min(a, 0x8000))
        if signed_b:
            b = neg(rng, min(b, 0x8000))
        if signed_c:
            c = neg(rng, c)
        return {"R12": a & M16, "R13": b & M16, "R14": c & M16}
    return gen


def two(rng):
    a = word(rng)
    r = rng.random()
    b = a if r < 0.15 else near(rng, a) if r < 0.35 else word(rng)
    return {"R12": a, "R13": b}


def clamp(rng):
    lo, hi = sorted((word(rng), word(rng))) if rng.random() < 0.8 else (word(rng), word(rng))
    v = rng.choice((near(rng, lo), near(rng, hi), word(rng)))
    return {"R12": v, "R13": lo, "R14": hi}


def ramp(rng):
    a, b = word(rng), word(rng)
    if rng.random() < 0.4:
        b = near(rng, a)
    d = abs(a - b)
    step = rng.choice((near(rng, d), word(rng), 0, d, d - 1 & M16, d + 1 & M16))
    return {"R12": a, "R13": b, "R14": step & M16}


def three(rng):
    return {"R12": word(rng), "R13": word(rng), "R14": word(rng)}


def one(rng):
    return {"R12": word(rng)}


def shift(rng):
    return rng.choice(tuple(range(16)) + (16, 17, 31, 0xFFFF)) if rng.random() < 0.8 else word(rng)


def mul_shift(signed=False):
    def gen(rng):
        s = shift(rng)
        if rng.random() < 0.6:
            a, b = prod_near(rng, ((0x10000 << (s & 15)), (0x8000 << (s & 15))), signed)
            if rng.random() < 0.5:
                a, b = b, a
        else:
            a, b = word(rng), word(rng)
        if signed:
            a = neg(rng, min(a, 0x8000))
        return {"R12": a, "R13": b, "R14": s}
    return gen


def long_shift(rng):
    x = rng.getrandbits(32) if rng.random() < 0.6 else rng.getrandbits(rng.randint(1, 31))
    s = shift(rng)
    if rng.random() < 0.3:       # just fits in 16 bits after the shift, or doesn't
        x = (rng.choice((0x10000, 0x8000)) << (s & 15)) + rng.randint(-2, 2)
    return {"R12": x & M16, "R13": x >> 16 & M16, "R14": s, "R3": 0}


def dword_times(limit_bits):
    """x (long) and c, the product near 2^limit_bits"""
    def gen(rng):
        c = word(rng) or 1
        if rng.random() < 0.6:
            x = ((1 << limit_bits) // c + rng.randint(-2, 2)) & M32
        else:
            x = rng.getrandbits(32)
        if limit_bits == 31 and rng.random() < 0.5:
            x = -x & M32
        return {"R12": x & M16, "R13": x >> 16, "R14": c}
    return gen


def div32(rng):
    d = word(rng)
    if rng.random() < 0.5 and d:
        q = rng.choice((rng.getrandbits(32) // max(d, 1), M32 // d, M32 // d - 1))
        n = min(M32, q * d + rng.choice((0, d // 2, (d - 1) // 2, (d + 1) // 2, d - 1)))
    else:
        n = rng.getrandbits(32)
    return {"R12": n & M16, "R13": n >> 16, "R14": d}


def two_dwords(rng):
    a = rng.getrandbits(32)
    b = rng.getrandbits(32) if rng.random() < 0.5 else (a ^ 0x80000000) + rng.randint(-2, 2) & M32
    return {"R12": a & M16, "R13": a >> 16, "R14": b & M16, "R15": b >> 16}


def dword(rng):
    x = rng.getrandbits(32)
    if rng.random() < 0.5:     # hi:lo that does or doesn't fit in 16 bits
        x = (rng.choice((0, M16, 1, 0xFFFE)) << 16 | word(rng))
    return {"R12": x & M16, "R13": x >> 16 & M16}


def bytes_sub(rng):
    sx = lambda v: v - 0x100 & M16 if v & 0x80 else v
    if rng.random() < 0.8:
        return {"R12": sx(rng.getrandbits(8)), "R13": sx(rng.getrandbits(8))}
    return {"R12": word(rng), "R13": word(rng)}


ARR = 0xC100


def argmax(rng):
    n = rng.randint(1, 40)
    vals = [rng.choice((word(rng), 0, M16, 5)) for _ in range(n)]
    data = b"".join(v.to_bytes(2, "little") for v in vals)
    return {"R12": ARR, "R13": n, ARR: data}


W, B, D = ("R4",), ("RL4",), ("R4", "R5")
N, NM = 1500, 3000

TESTS = [
    Case("MulDiv_S16_c", muldiv(signed_a=True, signed_c=True), returns=W, runs=NM),
    Case("MulDiv_Round_S16", muldiv(signed_b=True), returns=W, runs=NM),
    Case("Div_U32_U16_Round32", div32, returns=D, runs=NM),
    Case("Clamp_S16_SignedLimit", two, returns=W, runs=N),
    Case("Min_U16", two, returns=W, runs=N),
    Case("Clamp_S16", clamp, returns=W, runs=N),
    Case("Ramp_Down_U16", ramp, returns=W, runs=N),
    Case("Ramp_Toward_S16", ramp, returns=W, runs=N),
    Case("Clamp_U16", clamp, returns=W, runs=N),
    Case("Max_U16", two, returns=W, runs=N),
    Case("Min_S16", two, returns=W, runs=N),
    Case("Clamp_S16_3arg", clamp, returns=W, runs=N),
    Case("Clamp_U16_v2", clamp, returns=W, runs=N),
    Case("Ramp_Toward_U16", ramp, returns=W, runs=N),
    Case("Max_S16", two, returns=W, runs=N),
    Case("Mul_S16_Q9_Sat", mul((0x400000, 0x800000, 0xC00000, 0x1000000), signed_a=True), returns=W, runs=N),
    Case("Ramp_S16_Q5", three, returns=W, runs=N),
    Case("SignByBit7_fe0f", mul((0x100, 0x10000, 0x800000)), returns=B, runs=N),
    Case("Mul_Q14_Sat_S16", mul((0x20000000, 0x1FFFC000, 0x20004000), True, True), returns=W, runs=N),
    Case("MulDiv_S16_Sat", muldiv(signed_a=True), returns=W, runs=NM),
    Case("Mul_Q15_Sat_Signed", mul((0x40000000, 0x3FFF8000), signed_a=True), returns=W, runs=N),
    Case("Mul_S16_Q7_Sat", mul((0x8000, 0x10000, 0x18000)), returns=W, runs=N),
    Case("Read_MulDiv_MD", mul((0x100, 0x1000000)), returns=W, runs=N),
    Case("Mul_S16_S32", mul((0x10000, 0x40000000), signed_a=True), returns=D, runs=N),
    Case("Mul_U16_Hi", mul((0x10000, 0x80000000)), returns=W, runs=N),
    Case("Mul_S16_Sat16", mul((0x8000, 0x10000), signed_a=True), returns=W, runs=N),
    Case("Mul_Q15_Sat", mul((0x80000000, 0x40000000)), returns=W, runs=N),
    Case("Mul_U16_SatByte", mul((0x10000, 0x100)), returns=B, runs=N),
    Case("Mul_S16_Q15_Round", mul((0x40000000, 0x8000, 0x3FFF8000), True, True), returns=W, runs=N),
    Case("Mul_Shift_U16_Sat32", mul_shift(), returns=W, runs=N),
    Case("Mul_S16_Hi", mul((0x10000, 0x40000000), signed_a=True), returns=W, runs=N),
    Case("Mul_S16_Q23", mul((0x800000, 0x7FFF00), True, True), returns=W, runs=N),
    Case("Mul_U16_Sat16", mul((0x10000,)), returns=W, runs=N),
    Case("MulDiv_S16_PSW", dword_times(31), returns=D, runs=NM),
    Case("Mul_S8_Q7_Sat", mul((0x4000, 0x8000)), returns=W, runs=N),
    Case("Ret_Const_fe0f", mul((0x100, 0x10000)), returns=B, runs=N),
    Case("MulDiv_S16_Sat_v2", muldiv(signed_a=True, signed_b=True, signed_c=True), returns=W, runs=NM),
    Case("Mul_Frac_U16_Sat", mul((0x1000000,)), returns=W, runs=N),
    Case("Mul_S16_Hi_EAA0", mul((0x10000, 0x40000000), signed_a=True), returns=W, runs=N),
    Case("Mul_Frac_Sat_x2", mul((0x800000, 0x1000000)), returns=W, runs=N),
    Case("Read_MD_Signed", mul((0x100, 0x1000000), signed_a=True), returns=W, runs=N),
    Case("MulAdd_U32_Sat", dword_times(32), returns=D, runs=NM),
    Case("Shl3_Sat_S16", one, returns=W, runs=N),
    Case("ArgMax_U16_Arr", argmax, returns=W, runs=N),
    Case("Mul_Shift_U16_Sat", mul_shift(), returns=W, runs=N),
    Case("Max0_S16", one, returns=W, runs=N),
    Case("Lsr_U32", long_shift, returns=D, runs=N),
    Case("Mul_Shift_S16", mul_shift(signed=True), returns=W, runs=NM),
    Case("Sat_Sel_S16", dword, returns=W, runs=N),
    Case("Sat_U16_IfOvf", dword, returns=W, runs=N),
    Case("Abs_S16", one, returns=W, runs=N),
    Case("Sel_Ovf_U16", dword, returns=W, runs=N),
    Case("Sat_S8", one, returns=W, runs=N),
    Case("Lsr_U32_Ovf", long_shift, returns=W, runs=N),
    Case("Shl6_Sat_S16", one, returns=W, runs=N),
    Case("Sat_HiByte_ff", one, returns=W, runs=N),
    Case("Asr_S32", long_shift, returns=D, runs=N),
    Case("SatNeg_To_7fff", one, returns=W, runs=N),
    Case("Abs_S16_Safe", one, returns=W, runs=N),
    Case("Sat_Sub_S16_v2", two, returns=W, runs=N),
    Case("Sub_Floor0_S16", two, returns=W, runs=N),
    Case("Sat_Sub_S16", two, returns=W, runs=N),
    Case("Abs_Diff_S16", two, returns=W, runs=N),
    Case("sub_r12_13_ret_r4", two, returns=B, runs=N),
    Case("Abs_Diff_U16", two, returns=W, runs=N),
    Case("sub_r12_r13_rets_r4", two, returns=W, runs=N, new_func="Sat_Sub_U16"),
    Case("Sat_Sub_S8", bytes_sub, returns=B, runs=N),
    Case("subtract_r12_r13_negate_if_not_rets_r4", two, returns=W, runs=N),
    Case("Sat_Sub_S32", two_dwords, returns=D, runs=N),
    Case("Sat_Sub_S16_Min", two, returns=W, runs=N),
]
