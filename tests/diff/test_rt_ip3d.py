"""asw/rt/rt_ip3d.c against the assembly it replaced (rt_xword, rt_xword_2,
rt_xword_3, rt_xbyte, rt_xbyte_2, rt_xbyte_3, rt_xbyte_4).

Two kinds of run:

  - a random map in RAM: the descriptor at 0C100H, axis 1 at 0C200H, axis 2
    at 0C300H, the table at 0C400H, all on page 3. 1 to 12 breakpoints per
    axis, ascending, sometimes with repeated or out-of-order ones; values
    ascending, descending or random; each input on a breakpoint, one off it,
    below the first or above the last, or anywhere. A byte axis gets random
    high bytes in its input register too (only the low byte is compared, but
    the byte-table variants let it through in one place; see rt_ip3d.c).
  - one of the descriptors the firmware passes (calibration maps), with the
    inputs around their breakpoints.

Not tested: an axis with 0 breakpoints (no descriptor has one).
"""
import glob
import os
import re
import struct

from difftest import Case

REF = "e49d0c8"     # last commit with the assembly versions

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DESC, AX1, AX2, DATA = 0xC100, 0xC200, 0xC300, 0xC400   # page 3

# function: (axis 1 of bytes, axis 2 of bytes, table of bytes); R13 is axis 1
FUNCS = {
    "Get_IP_Word_3D_Table_DWord_XWord_YWord": (0, 0, 0),
    "Get_IP_Byte_3D_Table_DWord_XWord_YByte": (1, 0, 1),
    "Get_IP_Word_3D_Table_DWord_XWord_YByte": (1, 0, 0),
    "Get_IP_Byte_3D_Table_DWord_XByte_YByte": (1, 1, 1),
    "Get_IP_Word_3D_Table_DWord_XByte_YWord": (0, 1, 0),
    "Get_IP_Word_3D_Table_DWord_XByte_YByte": (1, 1, 0),
    "Get_IP_Byte_3D_Table_DWord_XByte_YWord": (0, 1, 1),
}


def real_descriptors():
    """{function: [descriptor address, ...]} from the callers' MOV R12,#DATA16 ..."""
    out = {}
    for f in glob.glob(os.path.join(REPO, "firmware", "**", "*.a66"), recursive=True):
        lines = [l.split(";")[0].strip() for l in open(f, errors="replace")]
        for i, l in enumerate(lines):
            m = re.search(r"CALLS .*\b(Get_IP_\w+_3D_Table_DWord_X\w+)", l)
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


def real_axes(desc, b1, b2):
    """the breakpoints of both axes of a real descriptor (it lies in page 28h, via DPP1)"""
    lin = 0xA0000 + (desc & 0x3FFF)
    out = []
    for k, byte in ((4, b1), (8, b2)):
        a = flash_word(lin + k + 2) * 0x4000 + flash_word(lin + k)
        if byte:
            n = FLASH[a - 0x80000]
            out.append(list(FLASH[a + 1 - 0x80000:a + 1 + n - 0x80000]) or [0])
        else:
            n = flash_word(a)
            out.append([flash_word(a + 2 + 2 * j) for j in range(n)] or [0])
    return out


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


def axis(rng, byte, n):
    top = 0xFF if byte else 0xFFFF
    bp = sorted(rng.randint(0, top) for _ in range(n))
    r = rng.random()
    if r < 0.1:
        rng.shuffle(bp)
    elif r < 0.7:
        bp = sorted(set(bp))
    return bp


def gen(name):
    b1, b2, bd = FUNCS[name]
    ytop = 0xFF if bd else 0xFFFF

    def inputs(rng):
        if REAL.get(name) and rng.random() < 0.3:
            d = rng.choice(REAL[name])
            a1, a2 = real_axes(d, b1, b2)
            return {"R12": d, "R13": pick(rng, a1, b1), "R14": pick(rng, a2, b2)}
        a1 = axis(rng, b1, rng.randint(1, 12))
        a2 = axis(rng, b2, rng.randint(1, 12))
        n1, n2 = len(a1), len(a2)
        vals = [rng.randint(0, ytop) for _ in range(n1 * n2)]
        r = rng.random()
        if r < 0.3:
            vals.sort()
        elif r < 0.6:
            vals.sort(reverse=True)
        ax = []
        for bp, byte in ((a1, b1), (a2, b2)):
            ax.append(bytes([len(bp)] + bp) if byte else struct.pack("<%dH" % (len(bp) + 1), len(bp), *bp))
        data = bytes(vals) if bd else struct.pack("<%dH" % len(vals), *vals)
        desc = struct.pack("<6H", DATA - 0xC000, 3, AX1 - 0xC000, 3, AX2 - 0xC000, 3)
        return {"R12": DESC, "R13": pick(rng, a1, b1), "R14": pick(rng, a2, b2),
                DESC: desc, AX1: ax[0], AX2: ax[1], DATA: data}
    return inputs


N = 3000
TESTS = [Case(name, gen(name), returns=("RL4",) if FUNCS[name][2] else ("R4",), runs=N)
         for name in FUNCS]
