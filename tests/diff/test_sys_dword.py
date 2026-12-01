"""asw/sys/sys_dword.c against the assembly it replaced (sys_dword.a66):
the 2D table reads at a breakpoint, not interpolated. (Its 3D lookup moved
to asw/rt/rt_ip3d.c and is tested in test_sys_tab3d.py.)

Two kinds of run:

  - a random table in RAM: the descriptor at 0C100H, the axis and the table on
    page 3 (0C000H-0FFFFH). 1 to 16 breakpoints, ascending, sometimes with
    repeated or out-of-order ones; values ascending, descending or random;
    the input on a breakpoint, one off it, below the first or above the last,
    or anywhere. A byte axis gets random high bytes in R13 too (only the low
    byte counts).
  - one of the descriptors the firmware passes (calibration curves), with the
    input around their breakpoints.

Not tested: an axis with 0 breakpoints (the result is read from before the
table; no descriptor has one).
"""
import glob
import os
import re
import struct

from difftest import Case

REF = "b2d4414"     # last commit with the assembly versions

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DESC, AXIS, DATA = 0xC100, 0xC200, 0xC400       # page 3: offsets 0100H, 0200H, 0400H


def real_descriptors():
    """{function: [descriptor address, ...]} from the callers' MOV R12,#DATA16 ..."""
    out = {}
    for f in glob.glob(os.path.join(REPO, "firmware", "**", "*.a66"), recursive=True):
        lines = [l.split(";")[0].strip() for l in open(f, errors="replace")]
        for i, l in enumerate(lines):
            m = re.search(r"CALLS .*\b(Get_\w+_2D_Table_DWord_Y\w+)", l)
            if not m:
                continue
            for l2 in reversed(lines[max(0, i - 15):i]):
                mm = re.match(r"(\w+:\s*)?MOV\s+R12,#DATA16 0([0-9A-F]{4})H$", l2)
                if mm:
                    out.setdefault(m.group(1), set()).add(int(mm.group(2), 16))
                    break
    return {k: sorted(v) for k, v in out.items()}


REAL = real_descriptors()
FLASH = open(os.path.join(REPO, "build", "out", "opengk01.bin"), "rb").read()  # at 80000H


def flash_word(a):
    return struct.unpack_from("<H", FLASH, a - 0x80000)[0]


def real_axis(desc, xb):
    """the breakpoints of a real descriptor (it lies in page 28h, via DPP1)"""
    lin = 0xA0000 + (desc & 0x3FFF)
    off, pag = flash_word(lin + 4), flash_word(lin + 6)
    a = pag * 0x4000 + off
    if xb:
        n = FLASH[a - 0x80000]
        return list(FLASH[a + 1 - 0x80000:a + 1 + n - 0x80000])
    n = flash_word(a)
    return [flash_word(a + 2 + 2 * k) for k in range(n)]


def pick_x(rng, bp, top):
    r = rng.random()
    if r < 0.5:
        return max(0, min(top, rng.choice(bp) + rng.choice((0, 0, -1, 1))))
    if r < 0.6:
        return rng.randint(0, bp[0]) if rng.random() < 0.5 else rng.randint(bp[-1], top)
    return rng.randint(0, top)


def gen(name, xb, yb):
    top = 0xFF if xb else 0xFFFF
    ytop = 0xFF if yb else 0xFFFF

    def inputs(rng):
        if REAL.get(name) and rng.random() < 0.3:
            d = rng.choice(REAL[name])
            bp = real_axis(d, xb) or [0]
            x = pick_x(rng, bp, top)
            if xb and rng.random() < 0.3:
                x |= rng.getrandbits(8) << 8
            return {"R12": d, "R13": x}
        n = rng.randint(1, 16)
        bp = sorted(rng.randint(0, top) for _ in range(n))
        r = rng.random()
        if r < 0.1:
            rng.shuffle(bp)
        elif r < 0.7:
            bp = sorted(set(bp)) or [0]
            n = len(bp)
        ys = [rng.randint(0, ytop) for _ in range(n)]
        r = rng.random()
        if r < 0.3:
            ys.sort()
        elif r < 0.6:
            ys.sort(reverse=True)
        x = pick_x(rng, bp, top)
        if xb and rng.random() < 0.3:
            x |= rng.getrandbits(8) << 8
        ax = bytes([n] + bp) if xb else struct.pack("<%dH" % (n + 1), n, *bp)
        data = bytes(ys) if yb else struct.pack("<%dH" % n, *ys)
        desc = struct.pack("<4H", DATA - 0xC000, 3, AXIS - 0xC000, 3)
        return {"R12": DESC, "R13": x, DESC: desc, AXIS: ax, DATA: data}
    return inputs


N = 3000
TESTS = [
    Case("Get_Word_2D_Table_DWord_YWord", gen("Get_Word_2D_Table_DWord_YWord", 0, 0),
         returns=("R4",), runs=N),
    Case("Get_Byte_2D_Table_DWord_YWord", gen("Get_Byte_2D_Table_DWord_YWord", 0, 1),
         returns=("RL4",), runs=N),
    Case("Get_Byte_2D_Table_DWord_YByte", gen("Get_Byte_2D_Table_DWord_YByte", 1, 1),
         returns=("RL4",), runs=N),
    Case("Get_Word_2D_Table_DWord_YByte", gen("Get_Word_2D_Table_DWord_YByte", 1, 0),
         returns=("R4",), runs=N),
]
