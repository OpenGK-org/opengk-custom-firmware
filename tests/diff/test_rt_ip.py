"""asw/rt/rt_ip.c against the assembly it replaced (the table lookups of
rt_ip.a66).

The lookups read where the axis lookups left their inputs (ip_idx, ip_frac at
0F516H/0F8BEH for Y, knk_idx_base, g_f518, g_f8c0 at 0F517H/0F518H/0F8C0H
for X); each run sets those and the table. Two kinds of run:

  - a random table in RAM at 0C400H (page 3, offset 0400H): 1 to 12 values
    per row and 1 to 12 rows, ascending, descending or random, with random
    bytes after it; indices in the table, fractions 0 or random (also at the
    last index, where the neighbour read is past the table).
  - one of the tables the callers pass (calibration), with small indices.
"""
import glob
import os
import re

from difftest import Case

REF = "32649f7"     # last commit with the assembly version

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
TAB = 0xC400        # page 3

# function: (3D, table of bytes)
FUNCS = {
    "Get_IP_Word_2D_Table": (0, 0),
    "Get_IP_Byte_2D_Table": (0, 1),
    "Get_IP_Word_3D_Table": (1, 0),
    "Get_IP_Byte_3D_Table": (1, 1),
}


def cal_syms():
    out = {}
    for l in open(os.path.join(REPO, "firmware", "cal", "cal.inc"), errors="replace"):
        m = re.match(r"(\w+)\s+EQU\s+0?([0-9A-F]+)H", l)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def real_tables():
    """{function: [linear address, ...]} from the callers' MOV R12,#DATA16 POF ..."""
    syms = cal_syms()
    out = {}
    for f in glob.glob(os.path.join(REPO, "firmware", "**", "*.a66"), recursive=True):
        lines = [l.split(";")[0].strip() for l in open(f, errors="replace")]
        for i, l in enumerate(lines):
            m = re.search(r"CALLS .*\b(Get_IP_\w+_[23]D_Table)\b", l)
            if not m or m.group(1) not in FUNCS:
                continue
            for l2 in reversed(lines[max(0, i - 4):i]):
                mm = re.match(r"(\w+:\s*)?MOV\s+R12,#DATA16 POF (\w+)$", l2)
                if mm:
                    v = mm.group(2)
                    a = int(v[:-1], 16) if re.fullmatch(r"0?[0-9A-F]+H", v) else syms.get(v)
                    if a is not None:
                        out.setdefault(m.group(1), set()).add(a)
                    break
    return {k: sorted(v) for k, v in out.items()}


REAL = real_tables()


def frac(rng):
    return 0 if rng.random() < 0.35 else rng.choice((1, 0x8000, 0xFFFF, rng.randint(1, 0xFFFF)))


def gen(name):
    is3d, byte = FUNCS[name]
    top = 0xFF if byte else 0xFFFF

    def inputs(rng):
        if REAL.get(name) and rng.random() < 0.3:
            a = rng.choice(REAL[name])
            nx, ny = rng.randint(1, 6), rng.randint(1, 6)
            regs = {"R12": a & 0x3FFF, "R13": a >> 14}
        else:
            nx, ny = rng.randint(1, 12), rng.randint(1, 12)
            vals = [rng.randint(0, top) for _ in range((nx if is3d else 1) * ny)]
            r = rng.random()
            if r < 0.3:
                vals.sort()
            elif r < 0.6:
                vals.sort(reverse=True)
            data = bytes(vals) if byte else b"".join(v.to_bytes(2, "little") for v in vals)
            data += bytes(rng.getrandbits(8) for _ in range(64))
            regs = {"R12": TAB - 0xC000, "R13": 3, TAB: data}
        xi, yi = rng.randrange(nx), rng.randrange(ny)
        xf, yf = frac(rng), frac(rng)
        regs[0xF516] = bytes([yi, xi, nx])
        regs[0xF8BE] = yf.to_bytes(2, "little") + xf.to_bytes(2, "little")
        return regs
    return inputs


TESTS = [Case(name, gen(name), returns=("RL4",) if FUNCS[name][1] else ("R4",), runs=3000)
         for name in FUNCS]
