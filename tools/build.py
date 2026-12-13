#!/usr/bin/env python3
"""Build the flashable 512 KB image from the firmware/ tree.

Link units (each is its own program, as the OEM built them separately):

  bsw   boot_low.a66 (vectors + runtime helpers) and boot_info.a66 (boot info
        block), each assembled on its own; the seg-8 bootloader (bootloader.a66,
        boot_icall.a66, the boot2 extensions and firmware/bsw/*.c, placed by
        firmware/boot_layout.txt) linked as one unit (tools/layout.py link_boot)
  asw   firmware/asw/** + firmware/custom/**, .c (compiled by tools/cc.py) and
        .a66, linked together (EXTERN/PUBLIC resolved across files, like L166).
        Module addresses come from firmware/layout.txt (tools/layout.py); every
        near call/jump is then checked to stay inside its 64 KB segment.
  cal   firmware/cal/opengk01.dat, copied to 0x90000 (file 0x10000)

Every byte lands at file offset `addr & 0x7FFFF`; two units writing the same
byte is an error.  Unwritten bytes stay 0xFF (erased flash).  Then the
identification strings from firmware/ids.txt are written in (tools/ids.py),
and the Boot, Calibration and Program checksums recomputed (tools/checksum.py).

Usage:
  python3 tools/build.py                 build -> build/out/opengk01.bin
  python3 tools/build.py --no-checksum   leave stored checksums as assembled
  python3 tools/build.py --no-a2l        skip the A2L (tools/gen_a2l.py, from the ;@a2l annotations)
                                         and the DBC (tools/gen_dbc.py)
  python3 tools/build.py --layout F      place the modules per F instead of firmware/layout.txt
"""
import argparse
import collections
import glob
import os
import sys
import time

import openc166

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cc  # noqa: E402
import checksum  # noqa: E402
import ids  # noqa: E402
import intel_hex  # noqa: E402
import layout  # noqa: E402

REPO = os.path.dirname(HERE)
FW_DIR = os.path.join(REPO, "firmware")
INC = [os.path.join(FW_DIR, "inc"), os.path.join(FW_DIR, "cal"), os.path.join(FW_DIR, "custom"),
       layout.GEN_ASM_INC]
FLASH = 0x80000
CAL_FILE, CAL_AT = os.path.join(FW_DIR, "cal", "opengk01.dat"), 0x10000
LAYOUT = os.path.join(FW_DIR, "layout.txt")
# openc166 warnings the inherited code triggers (Keil-style lint, not errors):
# far/interrupt returns outside PROC, JMPS offset truncation, odd-address DPP
# arithmetic.  Counted, not printed.  The EXTR-window checks (A110, A111) are
# printed: a short register or bit address names an ESFR only under EXTR.
QUIET = {"A62", "A78", "A80", "A134"}

ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
ap.add_argument("-o", "--output", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
ap.add_argument("--no-checksum", action="store_true")
ap.add_argument("--no-a2l", action="store_true", help="don't generate the A2L and the DBC next to the image")
ap.add_argument("--layout", default=None, help="module layout (default firmware/layout.txt)")
ap.add_argument("-v", "--verbose", action="store_true", help="print every warning")
args = ap.parse_args()
output_base = os.path.splitext(args.output)[0]
LAYOUT = os.path.abspath(args.layout) if args.layout else LAYOUT
bin_file = output_base + ".bin"
cpu_bin = output_base + "_8mbit.bin"
hex_file = output_base + "_8mbit.hex"

t0 = time.time()
img = bytearray(b"\xff" * FLASH)
owner = [None] * FLASH            # which unit wrote each byte (overlap check)
fail = False


def place(unit, addr, data):
    global fail
    for i, b in enumerate(data):
        off = (addr + i) & (FLASH - 1)
        if owner[off] is not None and owner[off] != unit:
            print("ERROR: %s and %s both write file offset 0x%05X" % (owner[off], unit, off))
            fail = True
            return
        owner[off] = unit
        img[off] = b


def report(unit, r):
    global fail
    for d in r.errors:
        print("  %s:%s: error %s %s" % (os.path.relpath(_file(d), REPO), d.line, d.code, d.message))
    warn = collections.Counter()
    for d in r.warnings:
        if d.code in QUIET and not args.verbose:
            warn[d.code] += 1
        else:
            print("  %s:%s: warning %s %s" % (os.path.relpath(_file(d), REPO), d.line, d.code, d.message))
    # OC1 = two sections overlap (a module with a fixed AT grew into its neighbour)
    if not r.ok or any(d.code == "OC1" for d in r.warnings):
        fail = True
    return warn


def _file(d):
    f = getattr(d, "file", None) or ""
    return f.decode() if isinstance(f, bytes) else f


def place_unit(unit, r):
    n = 0
    if r.ok:
        for ch in r.chunks:
            place(unit, ch.address, ch.data)
            n += len(ch.data)
    return n


# ---- bsw ------------------------------------------------------------------------------
# The bootloader and its boot2 extensions link first: the other units reach its entry
# points through the build/gen/inc/boot_syms.inc this writes (layout.link_boot).
try:
    r, boot_symbols = layout.link_boot(FW_DIR, INC)
except cc.CError as e:
    sys.exit("C FAILED (bootloader):\n" + "\n".join("  " + ln for ln in str(e).split("\n")))
report("bsw/bootloader.a66", r)
if not boot_symbols:
    fail = True
n = place_unit("bsw/bootloader.a66", r)
n_boot_c = len(cc.sources(cc.BOOT_TOPS))
print("bsw   %-28s %6d bytes%s" % ("bootloader.a66 + boot2 ext" + (" + %d C" % n_boot_c if n_boot_c else ""),
                                   n, "" if r.ok and boot_symbols else "  FAILED"))
boot_end = max((ch.address + len(ch.data) for ch in r.chunks if 0x88000 <= ch.address < 0x90000), default=0)
# every named label of the boot unit, for tools that call its functions (difftest)
boot_labels = {s.name: s.value for s in r.all_symbols if s.kind == "label"} if r.ok else {}
boot_unit = {os.path.normpath(os.path.join(FW_DIR, f)) for f in layout.BOOT_UNIT}
for f in sorted(glob.glob(os.path.join(FW_DIR, "bsw", "*.a66"))):
    if os.path.normpath(f) in boot_unit:
        continue
    r = openc166.assemble_many([(f, open(f, "rb").read())], include_dirs=INC, origin=0)
    report("bsw/" + os.path.basename(f), r)
    n = place_unit("bsw/" + os.path.basename(f), r)
    print("bsw   %-28s %6d bytes%s" % (os.path.basename(f), n, "" if r.ok else "  FAILED"))

# ---- asw (+ custom) --------------------------------------------------------------------
asw = sorted(glob.glob(os.path.join(FW_DIR, "asw", "**", "*.a66"), recursive=True))
custom = [f for f in layout.asw_sources(FW_DIR) if f not in asw]
asw_symbols = {}
try:
    c_mods = cc.compile_all(INC)
except cc.CError as e:
    sys.exit("C FAILED:\n" + "\n".join("  " + ln for ln in str(e).split("\n")))
n_c = sum(1 for name, _ in c_mods if name.endswith(".c"))
if c_mods:
    print("c     %d module(s), %s" % (n_c, cc.version(cc.clang())))
c_names = {path: name for name, path in c_mods}
try:
    r, addr, usage = layout.link(asw + custom + list(c_names), INC, LAYOUT, FW_DIR,
                                 cache=os.path.join(REPO, "build", "cache", "sizes.json"),
                                 names=c_names)
except layout.LayoutError as e:
    print("  layout: %s" % e)
    r, addr, usage, fail = None, None, None, True
if r is not None:
    w = report("asw", r)
    n = 0
    if r.ok and addr is not None:
        for ch in r.chunks:
            place("asw", ch.address, ch.data)
            n += len(ch.data)
        asw_symbols = {sym.name: sym.value for sym in r.all_symbols}
        lines = layout.listing_lines(r)
        for mod, line, msg, _ in layout.check_near(r, lines):
            print("  %s:%d: error %s" % (os.path.relpath(mod, REPO), line, msg))
            fail = True
    else:
        fail = True
    print("asw   %d modules + %d custom + %d C %6d bytes%s%s" % (
        len(asw), len(custom), n_c, n, "" if r.ok and addr is not None else "  FAILED",
        ("   (%s)" % ", ".join("%s x%d" % kv for kv in sorted(w.items()))) if w else ""))
    if usage:
        print("      " + "  ".join("%s %d%%" % (nm, 100 * (u - s0) // (e - s0)) for nm, s0, u, e in usage)
              + "   (region fill)")
    if addr:
        for m in sorted(addr):
            if not m.startswith("asw/"):
                print("      %-36s at 0x%05X" % (m, addr[m]))
        os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
        # PUBLIC labels and their addresses, for tools that call functions (tools/difftest.py)
        import json
        public = {sym.name: sym.value for sym in r.all_symbols if sym.kind == "label" and sym.exported}
        # the bootloader's labels; names are compared without case (difftest), and
        # one the application also has (in older references, KWP_Build_NegResponse) is 'bsw.NAME'
        taken = {n.upper() for n in public}
        for name, v in boot_labels.items():
            public["bsw." + name if name.upper() in taken else name] = v
        # and the aliases of those labels (a C alias is 'NAME EQU LABEL')
        code = set(public.values())
        public.update({sym.name: sym.value for sym in r.all_symbols
                       if sym.kind == "equ" and sym.exported and sym.value in code})
        # firmware/inc/tables.inc names the page-28H tables the C reads through DPP1:
        # each must be where its label is
        import re as _re
        upper = {n.upper(): v for n, v in public.items()}
        tables_inc = os.path.join(FW_DIR, "inc", "tables.inc")
        for line in (open(tables_inc) if os.path.exists(tables_inc) else ()):   # older trees: none
            m = _re.match(r"^(\w+)\s+EQU\s+0?([0-9A-Fa-f]+)H", line)
            if m and upper.get(m.group(1).upper()) != int(m.group(2), 16):
                print("ERROR: inc/tables.inc: %s is 0%sH, its label %s" % (
                    m.group(1), m.group(2),
                    "is at 0%05XH" % upper[m.group(1).upper()] if m.group(1).upper() in upper else "is missing"))
                fail = True
        with open(output_base + ".syms.json", "w") as sf:
            json.dump(dict(sorted(public.items())), sf, indent=0)
        with open(output_base + ".map", "w") as mf:
            mf.write("# module placement (firmware/layout.txt), address order\n")
            for m, a in sorted(addr.items(), key=lambda kv: kv[1]):
                mf.write("0x%05X  %s\n" % (a, m))

# ---- cal ------------------------------------------------------------------------------
cal = open(CAL_FILE, "rb").read()
if len(cal) != 0x10000:
    print("ERROR: %s must be 64 KB" % CAL_FILE)
    fail = True
else:
    place("cal", CAL_AT, cal)
    print("cal   %-28s %6d bytes" % (os.path.basename(CAL_FILE), len(cal)))

# The bootloader's cstart reads the two words at 13H:3FF0H (linear 4FFF0H, the flash's
# 0CFFF0H through the mirror) and, if they are A55AH C956H, jumps to 0C8004H without any
# check (docs/firmware/findings.md A3). That address is movable application code: no
# layout may put those four bytes there.
if img[0x4FFF0:0x4FFF4] == b"\x5a\xa5\x56\xc9":
    print("ERROR: 0xCFFF0 holds A55Ah C956h, the bootloader's reset shortcut to 0xC8004: "
          "change firmware/layout.txt")
    fail = True

if fail:
    sys.exit("build FAILED")

# ---- identification strings (firmware/ids.txt) ----------------------------------------
try:
    ids_set = ids.apply(img)
except ids.IdsError as e:
    sys.exit("build FAILED: %s" % e)
print("ids   " + "  ".join("%s %s" % kv for kv in ids_set.items()))

# ---- Program checksum zones -----------------------------------------------------------
# One zone per 64 KB segment, from the first to the last non-erased application byte
# (the header with the table itself, 0xA0000-0xA020F, is left out), so the ECU's
# checksum covers wherever the layout put the code.  Table at 0xA0010: CRC word,
# zone count, 0, then (first, last) linear addresses; room for 7 zones.
PROG_TABLE, PROG_SKIP, PROG_MAX = 0x20010, (0x20000, 0x20210), 7
zones = []
for seg in range(0xA, 0x10):
    lo = (seg << 16) & (FLASH - 1)
    used = [o for o in range(lo, lo + 0x10000)
            if owner[o] == "asw" and img[o] != 0xFF and not PROG_SKIP[0] <= o < PROG_SKIP[1]]
    if used:
        zones.append((seg << 16 | (used[0] & 0xFFFF), seg << 16 | (used[-1] & 0xFFFF)))
if len(zones) > PROG_MAX:
    sys.exit("build FAILED: %d Program checksum zones, the table holds %d" % (len(zones), PROG_MAX))
img[PROG_TABLE + 2] = len(zones)
img[PROG_TABLE + 3] = 0
for z, (first, last) in enumerate(zones):
    p = PROG_TABLE + 4 + 8 * z
    img[p:p + 8] = first.to_bytes(4, "little") + last.to_bytes(4, "little")

# ---- checksums ----------------------------------------------------------------------
# Cover the whole boot unit (the boot2 extensions and the bootloader's C behind them),
# without including the coherence trailer.
if boot_end > 0x8FFF0:
    sys.exit('the boot unit overlaps the boot coherence trailer')
img[0x3EFC:0x3F00] = (boot_end - 1).to_bytes(4, 'little')
if not args.no_checksum:
    for name, stored, comp, zs in checksum.fix(img):
        print("cks   %-12s %04X%s" % (name, comp, "" if stored == comp else "  (was %04X)" % stored))
    # code outside every checksum zone is not protected by the ECU's self-test
    zs = checksum.covered(img)
    loose = sum(1 for off in range(FLASH)
                if owner[off] == "asw" and img[off] != 0xFF and off >= 0x20210
                and not any(s <= off < e for s, e in zs))
    if loose:
        print("note  %d asw byte(s) lie outside the Program checksum zones" % loose)

os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
open(bin_file, "wb").write(img)
print("wrote %s (%.1fs)" % (os.path.relpath(bin_file, os.getcwd()), time.time() - t0))
with open(cpu_bin, "wb") as output:
    output.write(intel_hex.to_cpu_image(img))
print("wrote %s " % os.path.relpath(cpu_bin, os.getcwd()))
intel_hex.write_image(hex_file, img)
print("hex   %s" % os.path.relpath(hex_file, os.getcwd()))

# ---- A2L ------------------------------------------------------------------------------
# from the ;@a2l annotations in firmware/; the asw link's symbol table resolves
# annotated labels inside modules (e.g. new parameters in custom/)
if not args.no_a2l:
    import gen_a2l
    a2l = output_base + ".a2l"
    try:
        st = gen_a2l.generate(a2l, link_symbols=asw_symbols)
    except gen_a2l.A2LError as e:
        sys.exit("A2L FAILED: %s" % e)
    print("a2l   %s: %s" % (os.path.relpath(a2l, os.getcwd()), ", ".join("%d %s" % (v, k) for k, v in st.items())))

# ---- DBC ------------------------------------------------------------------------------
# the bus frames (tools/gen_dbc.py), checked against the CAN tables in this image;
# the scalings come from the ;@a2l conversions
if not args.no_a2l:
    import gen_dbc
    dbc = output_base + ".dbc"
    try:
        st = gen_dbc.generate(dbc, img=img, symbols=asw_symbols)
    except (gen_dbc.DBCError, gen_a2l.A2LError) as e:
        sys.exit("DBC FAILED: %s" % e)
    print("dbc   %s: %s" % (os.path.relpath(dbc, os.getcwd()), ", ".join("%d %s" % (v, k) for k, v in st.items())))
