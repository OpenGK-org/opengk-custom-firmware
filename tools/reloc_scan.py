#!/usr/bin/env python3
"""List raw (numeric) references into movable application code.

Modules can only be unpinned (SECTION ... AT dropped) once nothing refers to
their code or data by number.  RAM, SFRs, calibration (0x90000), the boot units
and the pinned low block of the application (header, vector trampolines and the
constant tables in page 28h, below PIN_END) don't move, so references to them
may stay numeric.  This tool reports every numeric operand or data word that
points at movable application code/data:

  ext     EXTP/EXTS with an immediate page (29h-3Fh) / segment (0Ah-0Fh)
  dpp     DPPn:<number> operand inside the movable range
  dppset  MOV DPPn,#page with a movable page
  segimm  MOV Rn,#segment/page next to a MOV Rm,#offset that together point at
          movable code: a far pointer built in registers
  data    DB/DW data holding an (offset, segment) far pointer to an instruction,
          or an (offset, page) pointer to a label, in movable code
  codeimm MOV Rn,#number into a register that a JMPI [Rn] jumps through (same bank)
  jmpi    a JMPI dispatch whose jump table isn't symbolic (DW SOF ...), or whose
          table couldn't be identified; a table the code names (the C
          compiler's EXTS #SEG LJTIn / [Ri+#SOF LJTIn]) is looked up by that
          label in its own module
  nearimm (--boot) an #immediate below 0C000H (above it is RAM) that is the offset
          of a line of the bootloader's body, not a bit mask, not a [Rn+#disp]
          displacement (data through the DPPs: the bootloader reads its own segment
          only with EXTS/EXTP, see ext) and not one of the flash-unlock and
          RAM-test patterns (NOT_ADDRESSES): a near pointer to its own code or
          data, such as the bounds of the flash driver it copies to RAM

A finding checked to need no relocation (a constant, a pointer covered elsewhere) is
acknowledged with ';@reloc-ok' at the end of
its line.  Exit status 1 while unacknowledged findings remain.

With --boot it scans the bootloader instead (its link unit and boot_low, whose
page 0 holds its jump tables): the movable code is the bootloader's body
(088000H up to the fixed boot2 extension at 08F4F8H), its segment 8 and pages
22h/23h, and its jump tables are read with DPP0 = 0 (page 0).  Inside the
bootloader a JMPI register's bank isn't tracked (it switches banks only in
cstart), so a MOV Rn,#number into any register some JMPI jumps through counts.

Usage: python3 tools/reloc_scan.py [--boot] [--all] [--cat CAT] [--file SUBSTR]
"""
import argparse
import collections
import glob
import os
import re
import sys

import openc166

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FW = os.path.join(REPO, "firmware")
INC = [os.path.join(FW, "inc"), os.path.join(FW, "cal"), os.path.join(FW, "custom"),
       os.path.join(os.path.dirname(FW), "build", "gen", "inc")]   # boot_syms.inc (layout.link_boot)
PIN_END = 0xA3F1A           # header, trampolines, page-28h constant tables stay put
ASW_END = 0x100000
DPP1_PAGE = 0x28            # DPP1 = page 28h (0xA0000) throughout the application

NUM = r"0*([0-9A-F]+)H"
IMM = r"#(?:DATA16\s+)?" + NUM


# what moves and how it is addressed: the application (default) or the bootloader (--boot)
ASW = dict(lo=PIN_END, hi=ASW_END, labels=(0xA0000, ASW_END), segs=range(0xA, 0x10),
           pages=range(0x29, 0x40), any_bank=False)
BOOT = dict(lo=0x88000, hi=0x8F4F8, labels=(0x88000, 0x90000), segs=(0x8,),
            pages=(0x22, 0x23), any_bank=True)
P = ASW
# constants that coincide with code offsets as the bootloader moves: the flash's
# unlock addresses and the RAM tests' patterns
NOT_ADDRESSES = {0x5554, 0x5555, 0x5556, 0xAAAA}


def movable(a):
    return P["lo"] <= a < P["hi"]


def link_bootloader():
    """the boot unit's link and boot_low's own (page 0, with the jump tables)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import layout
    rb, _ = layout.link_boot(FW, INC)
    if not rb.ok:
        sys.exit("boot link failed")
    f = os.path.join(FW, "bsw", "boot_low.a66")
    rl = openc166.assemble_many([(f, open(f, "rb").read())], include_dirs=INC, origin=0)
    if not rl.ok:
        sys.exit("boot_low failed")
    return rb, rl


def link():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import cc
    import layout
    rb, _ = layout.link_boot(FW, INC)     # writes boot_syms.inc, which the application includes
    if not rb.ok:
        sys.exit("boot link failed")
    files = layout.asw_sources(FW)
    try:
        c_mods = cc.compile_all(INC)      # C modules link as their generated assembly
    except cc.CError as e:
        sys.exit("C FAILED:\n%s" % e)
    names = {path: name for name, path in c_mods}
    r, addr, _ = layout.link(files + list(names), INC, os.path.join(FW, "layout.txt"), FW, names=names)
    if not r.ok or addr is None:
        sys.exit("asw link failed")
    return r


def listing_lines(r):
    """(file, source line, address, source) for every top-level source line."""
    out, mod, n, body = [], None, 0, False
    for raw in r.listing.split("\n"):
        if raw.startswith("MODULE "):
            mod, n, body = raw[7:].strip(), 0, False
            continue
        if raw.startswith("LOC "):
            body = True
            continue
        if raw.startswith(("SYMBOLS", "SECTIONS")):
            body = False
        if not body or raw.startswith("***") or not raw.strip():
            continue
        if raw[27:31].strip().startswith("+"):
            continue            # include-file line
        # fixed columns: LOC 0-7, OBJ 10-26, LINE right-aligned ending at 34, SOURCE from 39
        # (rows without a line number continue the object bytes of a long line)
        if not raw[29:35].strip().isdigit():
            continue
        n += 1
        loc, src = raw[0:8].strip(), raw[39:]
        addr = int(loc, 16) if loc and not loc.startswith("=") else None   # '=': EQU value
        out.append((mod, n, addr, src))
    return out


def data_bytes(src):
    """bytes of a DB/DW line with numeric operands only (None otherwise)."""
    m = re.match(r"\s*(D[BW])\s+([^;]*)", src, re.I)
    out = bytearray()
    for t in m.group(2).split(","):
        t = t.strip().upper()
        if not re.fullmatch(r"0*[0-9A-F]+H|\d+", t):
            return None
        v = int(t[:-1], 16) if t.endswith("H") else int(t)
        out += bytes([v & 0xFF]) if m.group(1).upper() == "DB" else bytes([v & 0xFF, v >> 8])
    return bytes(out)


def is_insn(src):
    t = src.split(";", 1)[0].strip()
    return bool(t) and not re.fullmatch(r"[\w?]+:", t) and not re.match(r"(D[BW]|DS)\s", t, re.I) \
        and "SECTION" not in t.upper() and " EQU " not in t.upper()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--all", action="store_true", help="also list acknowledged (;@reloc-ok) findings")
    ap.add_argument("--cat")
    ap.add_argument("--file")
    ap.add_argument("--boot", action="store_true", help="scan the bootloader instead of the application")
    a = ap.parse_args()
    global P
    if a.boot:
        P = BOOT
        r, rlow = link_bootloader()
        lines = listing_lines(r)
        low = listing_lines(rlow)
        insn = {addr for _, _, addr, src in lines if addr is not None and is_insn(src)}
        lines += low
    else:
        r = link()
        lines = listing_lines(r)
        insn = {addr for _, _, addr, src in lines if addr is not None and is_insn(src)}
    labels = collections.defaultdict(list)      # address -> code label names
    for s in r.all_symbols:
        if s.kind == "label" and P["labels"][0] <= s.value < P["labels"][1]:
            labels[s.value].append(s.name)
    label_at = {}                                # (module, LABEL) -> address of the line after it
    pending = []
    for mod_, _, addr_, src_ in lines:
        m_ = re.match(r"\s*([\w?]+):", src_)
        if m_:
            pending.append(m_.group(1).upper())
        if addr_ is not None and src_.split(";", 1)[0].strip() and not re.fullmatch(r"\s*[\w?]+:\s*", src_.split(";", 1)[0]):
            for n_ in pending:
                label_at[(mod_, n_)] = addr_
            pending = []
    sym_rows = {addr for _, _, addr, src in lines            # data rows written with symbols
                if addr is not None and re.match(r"\s*DW\s+.*\b(SOF|POF)\b", src, re.I)}

    found = []

    def add(cat, mod, line, addr, src, why):
        found.append((cat, mod, line, addr, src.strip(), why, ";@reloc-ok" in src))

    # register banks: ISRs switch banks (SCXT CP,#bank) and some resume through a code
    # pointer kept in a bank register (JMPI [Rn]); any MOV Rn,#number into such a
    # register, in that bank's context, is a code pointer
    def bank_walk():
        mod_prev, bank = None, None
        for i, (mod, line, addr, src) in enumerate(lines):
            if mod != mod_prev or src.lstrip().startswith("; ========"):
                mod_prev, bank = mod, None          # new module / function: bank unknown
            m = re.match(r"\s*(?:[\w?]+:)?\s*SCXT\s+CP\s*,\s*" + IMM, src.split(";", 1)[0], re.I)
            if m:
                bank = int(m.group(1), 16)
            yield i, mod, bank
    jmpi_regs = set()
    for i, mod, bank in bank_walk():
        m = re.match(r"\s*JMPI\s+cc_\w+\s*,\s*\[(R\d+)\]", lines[i][3], re.I)
        if m:
            if bank is not None or P["any_bank"]:
                jmpi_regs.add((bank, m.group(1).upper()))
    for i, mod, bank in bank_walk():
        line, addr, src = lines[i][1:]
        m = re.match(r"\s*(?:[\w?]+:)?\s*MOV\s+(R\d+)\s*,\s*" + IMM + r"\s*$", src.split(";", 1)[0], re.I)
        if m and addr is not None and ((bank, m.group(1).upper()) in jmpi_regs or
                                       (P["any_bank"] and any(rg == m.group(1).upper() for _, rg in jmpi_regs))):
            t = (addr & 0xF0000) | int(m.group(2), 16)
            if movable(t) and t in insn:
                add("codeimm", mod, line, addr, src, "code pointer 0x%05X for JMPI [%s]" % (t, m.group(1)))

    body_lines = set()
    if P is BOOT:
        body_lines = {addr for m, _, addr, src in lines
                      if addr is not None and movable(addr) and src.split(";", 1)[0].strip()
                      and " EQU " not in src.upper()}
    for i, (mod, line, addr, src) in enumerate(lines):
        code = src.split(";", 1)[0]
        u = code.upper()
        if body_lines and addr is not None and P["lo"] <= addr < 0x90000:
            for m in re.finditer(IMM, re.sub(r"\[R\d+\s*\+\s*#[^\]]*\]", "", u)):
                v = int(m.group(1), 16)
                if v in NOT_ADDRESSES:
                    continue
                t = 0x80000 | v
                # not RAM/SFR addresses (0C000H up: near data through DPP3) or bit masks
                if v < 0xC000 and t in body_lines and \
                        not re.match(r"\s*(?:[\w?]+:)?\s*(EXT[PS]R?|MOV\s+DPP|AND|OR|XOR|BFLD)", u):
                    add("nearimm", mod, line, addr, src, "-> 0x%05X %s" % (t, labels.get(t, [""])[0]))
        m = re.search(r"\bEXT(P|S)R?\s+#" + NUM, u)
        if m:
            v = int(m.group(2), 16)
            if (m.group(1) == "P" and v in P["pages"]) or (m.group(1) == "S" and v in P["segs"]):
                add("ext", mod, line, addr, src, "EXT%s %02Xh" % (m.group(1), v))
        for m in re.finditer(r"\bDPP([0-3]):" + NUM, u):
            if movable(int(m.group(2), 16)):
                add("dpp", mod, line, addr, src, "0x%05X" % int(m.group(2), 16))
        m = re.match(r"\s*(?:[\w?]+:)?\s*MOV\s+DPP[0-3]\s*,\s*" + IMM, u)
        if m and int(m.group(1), 16) in P["pages"]:
            add("dppset", mod, line, addr, src, "page %s" % m.group(1))

        # far pointer built in registers: MOV Rn,#seg|page with a MOV Rm,#offset nearby
        m = re.match(r"\s*(?:[\w?]+:)?\s*MOV\s+R\d+\s*,\s*" + IMM + r"\s*$", u)
        if m:
            v = int(m.group(1), 16)
            if v in P["segs"] or v in P["pages"]:
                for k in range(max(0, i - 4), min(len(lines), i + 5)):
                    if k == i or lines[k][0] != mod:
                        continue
                    mm = re.match(r"\s*(?:[\w?]+:)?\s*MOV\s+R\d+\s*,\s*" + IMM + r"\s*$",
                                  lines[k][3].split(";", 1)[0].upper())
                    if not mm:
                        continue
                    off = int(mm.group(1), 16)
                    t = (v << 16 | off) if v <= 0xF else v * 0x4000 + (off & 0x3FFF)
                    if movable(t) and (t in insn or t in labels):
                        add("segimm", mod, line, addr, src, "with #%04Xh -> 0x%05X" % (off, t))
                        break

        # pointers in numeric data
        obj = data_bytes(src) if re.match(r"\s*D[BW]\s", u) else None
        if addr is not None and obj and addr % 2 == 0:
            w = [obj[j] | obj[j + 1] << 8 for j in range(0, len(obj) - 1, 2)]
            for j in range(len(w) - 1):
                off, hi = w[j], w[j + 1]
                if hi in P["segs"] and movable(hi << 16 | off) and (hi << 16 | off) in insn:
                    t = hi << 16 | off
                    add("data", mod, line, addr + 2 * j, src,
                        "far ptr -> 0x%05X %s" % (t, labels.get(t, [""])[0]))
                elif hi in P["pages"] and off < 0x4000 and (hi * 0x4000 + off) in labels:
                    add("data", mod, line, addr + 2 * j, src,
                        "page ptr -> %s" % labels[hi * 0x4000 + off][0])

        # JMPI through a jump table: the table must be symbolic
        if addr is not None and re.match(r"\s*JMPI\s+cc_\w+\s*,\s*\[R\d+\]", code, re.I):
            named = None
            for k in range(max(0, i - 3), i):
                mm = re.search(r"\[R\d+\s*\+\s*#SOF\s+([\w?]+)\]", lines[k][3], re.I)
                if mm and lines[k][0] == mod:
                    named = mm.group(1)
            if named:
                ta = label_at.get((mod, named.upper()))
                if ta is None or ta not in sym_rows:
                    add("jmpi", mod, line, addr, src, "table %s not found or not symbolic" % named)
                continue
            tab = None
            for k in range(max(0, i - 3), i):
                p = lines[k][3].split(";", 1)[0].upper()
                mm = re.search(r"\+#(?:DATA16\s+)?" + NUM + r"\]", p) or \
                    re.search(r"ADD\s+R\d+\s*,\s*" + IMM, p)
                if mm:
                    tab = int(mm.group(1), 16)
            if P is BOOT and tab is not None and tab < 0x4000:
                ta = tab                        # read with DPP0 = 0: page 0 (boot_low)
                if ta not in sym_rows:
                    add("jmpi", mod, line, addr, src, "table 0x%05X not symbolic" % ta)
            elif tab is None or not 0x4000 <= tab < 0x8000:
                add("jmpi", mod, line, addr, src, "jump table not identified")
            else:
                ta = DPP1_PAGE * 0x4000 + tab - 0x4000
                if ta not in sym_rows:
                    add("jmpi", mod, line, addr, src, "table 0x%05X not symbolic" % ta)

    sel = [f for f in found if (a.all or not f[6]) and (not a.cat or f[0] == a.cat)
           and (not a.file or a.file in f[1])]
    for cat, mod, line, addr, src, why, ack in sel:
        print("%-6s %s:%d  %s  %-44s %s%s" % (cat, os.path.relpath(mod, REPO) if os.path.isabs(mod) else mod,
                                            line, "%06X" % addr if addr is not None else "------",
                                            src[:70], why, "  (ack)" if ack else ""))
    cnt = collections.Counter(f[0] for f in found if not f[6])
    ackd = sum(1 for f in found if f[6])
    print("\nopen: %s   acknowledged: %d" % (", ".join("%s %d" % kv for kv in sorted(cnt.items())) or "none", ackd))
    sys.exit(1 if cnt else 0)


if __name__ == "__main__":
    main()
