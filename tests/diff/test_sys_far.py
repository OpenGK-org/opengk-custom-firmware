"""asw/sys/sys_far.c against the assembly it replaced (sys_far.a66).

Get_Byte_Y_Axis leaves its index in RAM (ip_idx), which the RAM comparison
covers; the reads return R4 (RL4 for the bytes, which is all their callers
read). Same axes as tests/diff/test_sys_axis.py.

Two kinds of run:

  - a random axis in RAM at 0C200H (page 3, offset 0200H): 1 to 12
    breakpoints, ascending, sometimes with repeated or out-of-order ones; the
    input on a breakpoint, one off it, below the first or above the last, or
    anywhere. A byte axis gets random high bytes in R14 too.
  - one of the calibration axes the callers pass, with the inputs around its
    breakpoints.

Not tested: an axis with 0 breakpoints (no caller passes one).
"""
import glob
import os
import re
import struct

from difftest import Case

REF = "b2d4414"     # last commit with the assembly version

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
AX = 0xC200         # page 3

FUNCS = {"Get_Byte_Y_Axis": 1}


def cal_syms():
    out = {}
    for l in open(os.path.join(REPO, "firmware", "cal", "cal.inc"), errors="replace"):
        m = re.match(r"(\w+)\s+EQU\s+0?([0-9A-F]+)H", l)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def real_axes():
    """{function: [linear address, ...]} from the callers' MOV R12,#DATA16 POF ..."""
    syms = cal_syms()
    out = {}
    for f in glob.glob(os.path.join(REPO, "firmware", "**", "*.a66"), recursive=True):
        lines = [l.split(";")[0].strip() for l in open(f, errors="replace")]
        for i, l in enumerate(lines):
            m = re.search(r"CALLS .*\b(Get_\w+_Axis)\b", l)
            if not m or m.group(1) not in FUNCS:
                continue
            for l2 in reversed(lines[max(0, i - 8):i]):
                mm = re.match(r"(\w+:\s*)?MOV\s+R12,#DATA16 POF (\w+)$", l2)
                if mm:
                    v = mm.group(2)
                    a = int(v[:-1], 16) if re.fullmatch(r"0?[0-9A-F]+H", v) else syms.get(v)
                    if a is not None:
                        out.setdefault(m.group(1), set()).add(a)
                    break
    return {k: sorted(v) for k, v in out.items()}


REAL = real_axes()
FLASH = open(os.path.join(REPO, "build", "out", "opengk01.bin"), "rb").read()  # at 80000H


def real_bp(a, byte):
    if byte:
        n = FLASH[a - 0x80000]
        return list(FLASH[a + 1 - 0x80000:a + 1 + n - 0x80000]) or [0]
    n = struct.unpack_from("<H", FLASH, a - 0x80000)[0]
    return list(struct.unpack_from("<%dH" % n, FLASH, a + 2 - 0x80000)) or [0]


def pick(rng, bp, byte):
    top = 0xFF if byte else 0xFFFF
    r = rng.random()
    if r < 0.5:
        x = max(0, min(top, rng.choice(bp) + rng.choice((0, 0, -1, 1))))
    elif r < 0.65:
        x = rng.randint(0, bp[0]) if rng.random() < 0.5 else rng.randint(bp[-1], top)
    else:
        x = rng.randint(0, top)
    if byte and rng.random() < 0.3:
        x |= rng.getrandbits(8) << 8
    return x


def gen(name):
    byte = FUNCS[name]
    top = 0xFF if byte else 0xFFFF

    def inputs(rng):
        if REAL.get(name) and rng.random() < 0.3:
            a = rng.choice(REAL[name])
            return {"R12": a & 0x3FFF, "R13": a >> 14, "R14": pick(rng, real_bp(a, byte), byte)}
        bp = sorted(rng.randint(0, top) for _ in range(rng.randint(1, 12)))
        r = rng.random()
        if r < 0.1:
            rng.shuffle(bp)
        elif r < 0.7:
            bp = sorted(set(bp))
        ax = bytes([len(bp)] + bp) if byte else struct.pack("<%dH" % (len(bp) + 1), len(bp), *bp)
        return {"R12": AX - 0xC000, "R13": 3, "R14": pick(rng, bp, byte), AX: ax}
    return inputs


IP_IDX, X_IDX, X_N = 0xF516, 0xF517, 0xF518
TAB = 0xC400        # page 3


def table(scaled, word):
    """a table in RAM and indices inside it (outside, the read could reach
    SFRs, which differ between the two images)"""
    def gen(rng):
        n = rng.randint(1, 16)
        rows = rng.randint(1, 16)
        size = (2 if word else 1) * (n * rows if scaled else rows)
        data = bytes(rng.getrandbits(8) for _ in range(size))
        yi, xi = rng.randrange(rows), rng.randrange(n)
        return {"R12": TAB - 0xC000, "R13": 3, TAB: data, IP_IDX: bytes([yi]),
                X_IDX: bytes([xi]), X_N: bytes([n])}
    return gen


TESTS = [Case(name, gen(name), returns=(), runs=3000) for name in FUNCS]
TESTS += [
    Case("Read_Byte_Far", table(False, False), returns=("RL4",), runs=3000),
    Case("Read_Byte_Far_Scaled", table(True, False), returns=("RL4",), runs=3000),
    Case("Read_Word_Far", table(False, True), returns=("R4",), runs=3000),
]
