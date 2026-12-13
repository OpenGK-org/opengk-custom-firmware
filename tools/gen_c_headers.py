#!/usr/bin/env python3
"""C headers for the firmware's shared symbols, generated from the assembler includes.

  firmware/inc/zone_syms.inc  ->  zone_syms.h   RAM variables, bit-addressable words, SFRs
  firmware/cal/cal.inc        ->  cal.h         calibration labels
  firmware/inc/kwp_ids.inc    ->  kwp_ids.h     KWP2000 sessions, SIDs, NRCs (enums)
  firmware/inc/ccp_ids.inc    ->  ccp_ids.h     CCP commands, errors, resources (enums)
  firmware/inc/obd_ids.inc    ->  obd_ids.h     OBD PIDs, mode 09 info types (enums)
  firmware/inc/dtc_ids.inc    ->  dtc_ids.h     the DTCs by descriptor index (enum)
  firmware/inc/smartra_ids.inc -> smartra_ids.h the SMARTRA link's addresses, actions, NAK codes (enums)

The .inc files stay the single source of truth (addresses and ;@a2l annotations);
C modules include these headers and use the same names as the assembly.

zone_syms.h, for `name EQU addr` (16-bit addresses):
  - a type from the ;@a2l MEASUREMENT annotation above it: `name` is an extern
    variable of that type, accessed exactly as the assembly does (a plain
    16-bit address through whatever DPP is current). Its assembly name is upper
    case (A166 without $CASE); zone_syms_pub.a66, generated alongside and linked
    when there are C modules, makes the addresses PUBLIC. Being declarations,
    not macros, the names don't clash with locals (`map`, `amp`);
  - a mask= in the annotation (a flag): also `name__mask`, for ZS_TEST(name),
    ZS_SET(name), ZS_CLR(name);
  - no annotation: only `name__addr`; pick the width with ZS_U8(name),
    ZS_U16(name), ZS_S16(name) ...  Add a type annotation when a module that
    uses it moves to C;
  - `DEFA` words, and every variable in the bit-addressable RAM (0FD00H-0FDFFH):
    volatile, so single-bit changes compile to BSET/BCLR (atomic with respect
    to interrupts), as in the assembly;
  - SFRs (0F000H-0FFFFH) through ZS_SFR8(name) / ZS_SFR16(name): volatile;
  - `DEFA` words and `DEFR` registers: lvalues (volatile unsigned int) at
    their addresses, as macros.

tables.h, for the application's constant tables in page 28H (inc/tables.inc):
  `name__addr` (linear) and `name__near` (through DPP1 = 28h).

cal.h, for linear calibration addresses (0x90000..0x9FFFF):
  - every label: `name__addr` (linear), CAL_POF(name) / CAL_PAG(name) for the
    page:offset pairs the Get_IP_* runtime takes;
  - labels in a page the application's DPPs map (DPP0 = 24h, DPP1 = 28h,
    DPP2 = 25h, DPP3 = 3, see ASW_DPP): `name__near`, the 16-bit address that
    reaches it, and CAL_U8(name), CAL_U16(name) ... to read it;
  - VALUE annotations: `name` is a const lvalue of the annotated type, near when
    the page is mapped, `_huge` (EXTS) otherwise.

The near view assumes the application's standard DPP setup. Code that runs with
another DPP0 (the README mentions functions with DPP0 = page 3) must use the
_huge accessors (CAL_HU8 ...) instead.

Usage: gen_c_headers.py [-o OUTDIR]   (default build/gen/include)
"""
import argparse
import os
import re

import layout

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FW = os.path.join(REPO, "firmware")

ASW_DPP = dict(enumerate(layout.ASW_DPP))

CTYPE = {
    "UBYTE": "unsigned char", "SBYTE": "signed char",
    "UWORD": "unsigned int", "SWORD": "signed int",
    "ULONG": "unsigned long", "SLONG": "signed long",
}

C_RESERVED = {
    "auto", "break", "case", "char", "const", "continue", "default", "do", "double",
    "else", "enum", "extern", "float", "for", "goto", "if", "inline", "int", "long",
    "register", "restrict", "return", "short", "signed", "sizeof", "static", "struct",
    "switch", "typedef", "union", "unsigned", "void", "volatile", "while",
}

DEF_RE = re.compile(r"^([A-Za-z_?][\w?]*)\s+(EQU|DEFA|DEFR)\s+0*([0-9A-Fa-f]+)H\b")
A2L_RE = re.compile(r"^;@a2l\s+(MEASUREMENT|VALUE|CURVE|MAP|AXIS)\s+(\w+)")
MASK_RE = re.compile(r"\bmask=(0x[0-9A-Fa-f]+|\d+)")
# a named bit of a word: "name BIT word.n" (n decimal, or hex with H)
BIT_RE = re.compile(r"^([A-Za-z_]\w*)\s+BIT\s+([A-Za-z_]\w*)\.(0*[0-9A-Fa-f]+H|\d+)\b")


def parse(path):
    """[(name, kind, value, a2l kind or None, dtype or None, mask or None)] in file order."""
    out, pending = [], None
    for raw in open(path, encoding="utf-8", errors="replace"):
        line = raw.strip()
        m = A2L_RE.match(line)
        if m:
            mk = MASK_RE.search(line)
            pending = (m.group(1), m.group(2), int(mk.group(1), 0) if mk else None)
            continue
        m = BIT_RE.match(line)
        if m:
            b = m.group(3)
            out.append((m.group(1), "BIT", (m.group(2), int(b[:-1], 16) if b[-1] in "Hh" else int(b)),
                        None, None, None))
            pending = None
            continue
        m = DEF_RE.match(line)
        if m:
            name, kind, val = m.group(1), m.group(2).upper(), int(m.group(3), 16)
            a2l, dtype, mask = pending if pending else (None, None, None)
            out.append((name, kind, val, a2l, dtype, mask))
            pending = None
        elif line and not line.startswith(";"):
            pending = None
    return out


def usable(name, seen):
    if "?" in name or name in C_RESERVED or name.lower() in seen:
        return False
    seen.add(name.lower())
    return True


def near_view(linear):
    """16-bit address that reaches `linear` through the application's DPPs, or None."""
    page = linear >> 14
    for n, p in ASW_DPP.items():
        if p == page:
            return (n << 14) | (linear & 0x3FFF)
    return None


HEAD = """/* Generated by tools/gen_c_headers.py from firmware/%s. Do not edit. */
#ifndef %s
#define %s
"""


def gen_zone(src, dst):
    syms = parse(src)
    # the bit-addressable words (DEFA, 0FD00H-0FDFFH) by address, for the flags' word and bit
    words = {}
    for name, kind, val, *_ in syms:
        if kind == "DEFA" and 0xFD00 <= val <= 0xFDFF and val not in words and "?" not in name:
            words[val] = name
    seen, lines, public = set(), [], []
    for name, kind, val, a2l, dtype, mask in syms:
        if not usable(name, seen):
            continue
        if kind == "BIT":
            # a named bit (no A2L object): FLAG(name), GETFLAG(name), PUTFLAG(v, name)
            lines.append("#define %s__word %s" % (name, val[0]))
            lines.append("#define %s__bit %d" % (name, val[1]))
            continue
        lines.append("#define %s__addr 0x%04XU" % (name, val))
        if mask is not None:
            lines.append("#define %s__mask 0x%02XU" % (name, mask))
            # the flag as a bit of its word: FLAG(name), GETFLAG(name), PUTFLAG(v, name) (bits.h)
            if mask and not mask & (mask - 1) and dtype in ("UBYTE", "SBYTE", "UWORD", "SWORD"):
                word = words.get(val & ~1)
                bit = mask.bit_length() - 1 + (8 * (val & 1) if dtype.endswith("BYTE") else 0)
                if word is not None and bit < 16:
                    lines.append("#define %s__word %s" % (name, word))
                    lines.append("#define %s__bit %d" % (name, bit))
        if kind in ("DEFA", "DEFR"):
            lines.append("#define %s (*(volatile unsigned int *)0x%04XU)" % (name, val))
        elif a2l == "MEASUREMENT" and dtype in CTYPE:
            vol = "volatile " if 0xFD00 <= val <= 0xFDFF else ""
            lines.append('extern %s%s %s __asm__("%s");' % (vol, CTYPE[dtype], name, name.upper()))
            public.append(name)
    with open(dst, "w") as f:
        f.write(HEAD % ("inc/zone_syms.inc", "ZONE_SYMS_H", "ZONE_SYMS_H"))
        f.write("""
/* A symbol without a type annotation, read or written at a chosen width. */
#define ZS_U8(n)  (*(unsigned char *)n##__addr)
#define ZS_S8(n)  (*(signed char *)n##__addr)
#define ZS_U16(n) (*(unsigned int *)n##__addr)
#define ZS_S16(n) (*(signed int *)n##__addr)
#define ZS_U32(n) (*(unsigned long *)n##__addr)
#define ZS_S32(n) (*(signed long *)n##__addr)

/* A special function register (0F000H-0FFFFH: the ESFRs, the PEC pointers and
   the SFRs), volatile: every access in the source is one access on the bus, in
   order, as the hardware needs; a single-bit change stays one BSET/BCLR. A
   symbol below 0F000H does not compile. */
#define ZS_SFR_ADDR(n) (n##__addr + 0 * sizeof(char[n##__addr >= 0xF000U ? 1 : -1]))
#define ZS_SFR8(n)  (*(volatile unsigned char *)ZS_SFR_ADDR(n))
#define ZS_SFR16(n) (*(volatile unsigned int *)ZS_SFR_ADDR(n))

/* A flag: a variable whose annotation has mask= (one bit of a byte or word).
   Through its fixed address, so in the bit-addressable RAM the compiler can
   test and change the bit in place (JB, BSET, BCLR), as the assembly does. */
#define ZS_FLAG(n) (*(volatile __typeof__(n) *)n##__addr)
#define ZS_TEST(n) ((ZS_FLAG(n) & n##__mask) != 0)
#define ZS_SET(n)  (ZS_FLAG(n) |= n##__mask)
#define ZS_CLR(n)  (ZS_FLAG(n) &= (__typeof__(n))~n##__mask)

""")
        f.write("\n".join(lines))
        f.write("\n\n#endif\n")
    with open(os.path.join(os.path.dirname(dst), "..", "zone_syms_pub.a66"), "w") as f:
        f.write("; Generated by tools/gen_c_headers.py: the typed zone_syms.inc names, PUBLIC\n"
                "; for the extern declarations in zone_syms.h. Do not edit.\n"
                "$MOD167\n$SEGMENTED\n$INCLUDE (zone_syms.inc)\n")
        for i in range(0, len(public), 8):
            f.write("PUBLIC  %s\n" % ", ".join(public[i:i + 8]))
        f.write("        END\n")
    return len(lines)


def gen_cal(src, dst):
    syms = parse(src)
    seen, lines = set(), []
    for name, kind, val, a2l, dtype, _ in syms:
        if kind != "EQU" or not usable(name, seen):
            continue
        lines.append("#define %s__addr 0x%05XUL" % (name, val))
        nv = near_view(val)
        if nv is not None:
            lines.append("#define %s__near 0x%04XU" % (name, nv))
        if a2l == "VALUE" and dtype in CTYPE:
            if nv is not None:
                lines.append("#define %s (*(const %s *)0x%04XU)" % (name, CTYPE[dtype], nv))
            else:
                lines.append("#define %s (*(const %s _huge *)0x%05XUL)" % (name, CTYPE[dtype], val))
    with open(dst, "w") as f:
        f.write(HEAD % ("cal/cal.inc", "CAL_H", "CAL_H"))
        f.write("""
/* page:offset of a calibration object, as Get_IP_* takes it (R12 = POF, R13 = PAG) */
#define CAL_POF(n) ((unsigned int)(n##__addr & 0x3FFFUL))
#define CAL_PAG(n) ((unsigned int)(n##__addr >> 14))

/* read through the application's DPPs (only for labels that have __near) */
#define CAL_U8(n)  (*(const unsigned char *)n##__near)
#define CAL_S8(n)  (*(const signed char *)n##__near)
#define CAL_U16(n) (*(const unsigned int *)n##__near)
#define CAL_S16(n) (*(const signed int *)n##__near)

/* read with EXTS, independent of the DPPs */
#define CAL_HU8(n)  (*(const unsigned char _huge *)n##__addr)
#define CAL_HS8(n)  (*(const signed char _huge *)n##__addr)
#define CAL_HU16(n) (*(const unsigned int _huge *)n##__addr)
#define CAL_HS16(n) (*(const signed int _huge *)n##__addr)

""")
        f.write("\n".join(lines))
        f.write("\n\n#endif\n")
    return len(lines)


def gen_tables(src, dst):
    """tables.h: the application's constant tables in page 28H (firmware/inc/tables.inc):
    `name__addr` (linear) and `name__near` (through DPP1)."""
    seen, lines = set(), []
    for name, kind, val, *_ in parse(src):
        if kind != "EQU" or not usable(name, seen):
            continue
        lines.append("#define %s__addr 0x%05XUL" % (name, val))
        nv = near_view(val)
        if nv is not None:
            lines.append("#define %s__near 0x%04XU" % (name, nv))
    with open(dst, "w") as f:
        f.write(HEAD % ("inc/tables.inc", "TABLES_H", "TABLES_H"))
        f.write("\n".join(lines))
        f.write("\n\n#endif\n")
    return len(lines)


def gen_boot(src, dst):
    """boot_syms.h: `name__addr`, the linear address of each of the bootloader's
    entry points (build/gen/inc/boot_syms.inc, written by its link)."""
    seen, lines = set(), []
    for name, kind, val, *_ in parse(src):
        if usable(name, seen):
            lines.append("#define %s__addr 0x%05XUL" % (name, val))
    guard = "BOOT_SYMS_H"
    with open(dst, "w") as f:
        f.write("/* Generated by tools/gen_c_headers.py from build/gen/inc/boot_syms.inc. Do not edit. */\n"
                "#ifndef %s\n#define %s\n%s\n#endif\n" % (guard, guard, "\n".join(lines)))
    return len(lines)



def gen_enums(src, dst):
    """kwp_ids.inc, ccp_ids.inc: each ";@enum name" group of EQUs becomes a C enum, the EQU's
    comment its comment."""
    guard = os.path.basename(dst).upper().replace(".", "_")
    out, cur = [], None
    for raw in open(src, encoding="utf-8"):
        line = raw.rstrip("\n")
        m = re.match(r"^;@enum\s+(\w+)", line)
        if m:
            if cur:
                out.append("};\n")
            cur = m.group(1)
            out.append("enum %s {" % cur)
            continue
        m = re.match(r"^(\w+)\s+EQU\s+0*([0-9A-Fa-f]+)H\b\s*(?:;\s*(.*))?$", line)
        if m and cur:
            name, val, com = m.group(1), int(m.group(2), 16), m.group(3)
            digits = re.search(r"_0x([0-9A-Fa-f]+)_", name)      # as wide as the name's value
            width = len(digits.group(1)) if digits else 2
            out.append("    %s = 0x%0*X,%s" % (name, width, val, "    /* %s */" % com if com else ""))
        elif line.startswith("; ") and cur and out[-1].endswith("{"):
            out.append("    /* %s */" % line[2:])
    if cur:
        out.append("};\n")
    with open(dst, "w") as f:
        f.write(HEAD % ("inc/" + os.path.basename(src), guard, guard))
        f.write("\n" + "\n".join(out) + "\n#endif\n")
    return len(out)


def generate(outdir):
    os.makedirs(outdir, exist_ok=True)
    targets = [
        (os.path.join(FW, "inc", "zone_syms.inc"), os.path.join(outdir, "zone_syms.h"), gen_zone),
        (os.path.join(FW, "cal", "cal.inc"), os.path.join(outdir, "cal.h"), gen_cal),
    ]
    # the named codes; not in the older trees difftest builds its references from (it
    # gives them this script)
    for name in ("kwp_ids", "ccp_ids", "obd_ids", "dtc_ids", "smartra_ids"):
        src = os.path.join(FW, "inc", name + ".inc")
        if os.path.exists(src):
            targets.append((src, os.path.join(outdir, name + ".h"), gen_enums))
    tables = os.path.join(FW, "inc", "tables.inc")
    if os.path.exists(tables):      # not in the trees difftest builds its references from
        targets.append((tables, os.path.join(outdir, "tables.h"), gen_tables))
    boot = os.path.join(layout.GEN_ASM_INC, "boot_syms.inc")
    if os.path.exists(boot):        # the boot link writes it (tools/build.py)
        targets.append((boot, os.path.join(outdir, "boot_syms.h"), gen_boot))
    for src, dst, fn in targets:
        # regenerate only when the source changed, so clang's inputs keep their mtimes
        if os.path.exists(dst) and os.path.getmtime(dst) >= max(os.path.getmtime(src), os.path.getmtime(__file__)):
            continue
        fn(src, dst)
    return outdir


def public_module(outdir):
    """the generated module that makes zone_syms.h's variables PUBLIC."""
    return os.path.normpath(os.path.join(outdir, "..", "zone_syms_pub.a66"))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-o", "--outdir", default=os.path.join(REPO, "build", "gen", "include"))
    a = ap.parse_args()
    print(generate(a.outdir))
