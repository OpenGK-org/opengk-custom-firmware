#!/usr/bin/env python3
"""List the C calls that give a word to a byte axis (finding M2).

A byte axis compares only the low byte of its input (asw/rt/ip.h), so an
input over 255 wraps round instead of stopping at the last breakpoint.
This check compiles every C module (-fsyntax-only) against a copy of
inc/rt.h in which each byte-axis input of the lookups must have a char
type: any other type is a compile error at that call, and the call is
listed with the expression it passes. A listed call is not necessarily
wrong (a word variable can hold only byte values): look at its range.

The 3D lookups' OEM names have X and Y the other way round (rt_ip3d.c):
in ..._XByte_YWord(t, x, y) the byte axis is the second input's.

Usage: python3 tools/check_byte_axes.py   (after a build: it needs build/gen/include)
Prints the calls; exits 0.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FW = os.path.join(REPO, "firmware")
sys.path.insert(0, HERE)
import cc  # noqa: E402

AXIS = ("Get_IP_Byte_X_Axis", "Get_IP_Byte_Y_Axis", "Get_Byte_X_Axis", "Get_Byte_Y_Axis")
CHAR = re.compile(r"^(ZS_U8\(|ZS_S8\(|U8\(|\(unsigned char\)|\(signed char\)|FLAG\(|0x[0-9A-Fa-f]+U?$|\d+U?$)")


def byte_inputs(name):
    """the indices (0-based, after the first argument) of the byte-axis inputs"""
    if name in AXIS:
        return [2]                       # (offset, page, x), or (CAL_AT(...), x)
    if "_2D_Table_DWord_YByte" in name:
        return [1]                       # (t, x)
    if "_3D_Table_" in name:             # (t, x, y): Y goes with x, X with y
        return ([1] if name.endswith("_YByte") else []) + ([2] if "_XByte_" in name + "_" else [])
    return []


def shadow_rt(dst):
    s = open(os.path.join(FW, "inc", "rt.h")).read()
    add = ["", "/* tools/check_byte_axes.py: a byte-axis input must be a char type */",
           "#define M2OK(x) _Generic((x), unsigned char: 1, signed char: 1, char: 1, _Bool: 1, "
           "default: -1)",
           "#define M2CHK(x) ((x) + 0 * sizeof(char[M2OK(x)]))",
           "#define M2CHK2(x) ((x) + 0 * sizeof(struct { int m2_second_input : M2OK(x); }))",
           "#define M2_A3(o, p, x) o, p, M2CHK(x)"]
    for name in dict.fromkeys(re.findall(r"\b(Get_\w+)\(", s)):
        idx = byte_inputs(name)
        if not idx:
            continue
        if name in AXIS:
            add.append("#define %s(...) %s(M2_A3(__VA_ARGS__))" % (name, name))
        elif "_2D_" in name:
            add.append("#define %s(t, x) %s(t, M2CHK(x))" % (name, name))
        else:
            add.append("#define %s(t, x, y) %s(t, %s, %s)" % (
                name, name, "M2CHK(x)" if 1 in idx else "x", "M2CHK2(y)" if 2 in idx else "y"))
    i = s.rindex("#endif")
    open(os.path.join(dst, "rt.h"), "w").write(s[:i] + "\n".join(add) + "\n" + s[i:])


def call_args(src, pos):
    m = re.match(r"(Get_\w+)\(", src[pos:])
    if not m:
        return None, []
    k, d, cur, args = pos + m.end(), 0, "", []
    while k < len(src):
        c = src[k]
        if c in "([":
            d += 1
        elif c in ")]":
            if d == 0:
                args.append(cur)
                break
            d -= 1
        if c == "," and d == 0:
            args.append(cur)
            cur = ""
        else:
            cur += c
        k += 1
    args = [" ".join(a.split()) for a in args]
    if m.group(1) in AXIS and args and args[0].startswith("CAL_AT"):
        args = [args[0], "(page)"] + args[1:]
    return m.group(1), args


def main():
    clang = cc.clang()
    if not clang:
        sys.exit("no C166 clang (see docs/c-migration.md)")
    gen = os.path.join(REPO, "build", "gen", "include")
    if not os.path.isdir(gen):
        sys.exit("build first: build/gen/include is missing")
    srcs = [s for s in cc.sources() if "/asw/rt/" not in s.replace(os.sep, "/")
            and not s.endswith(("sys_far.c", "sys_axis.c"))]   # the lookups themselves
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        shadow_rt(tmp)
        for src in srcs:
            r = subprocess.run([clang, "--target=c166", "-mabi=small", "-std=c99", "-ffreestanding",
                                "-fno-builtin", "-nostdlibinc", "-fsyntax-only", "-ferror-limit=0",
                                "-Wno-everything", "-I" + tmp, "-I" + gen, "-I" + FW,
                                "-I" + os.path.join(FW, "inc"), src],
                               capture_output=True, text=True, timeout=120)
            text = open(src).read()
            lines = text.split("\n")
            # a negative array size: the first byte input (or the only one);
            # a negative bit-field width: the second input of a 3D lookup
            for m in re.finditer(r"^(.+?):(\d+):(\d+): error: (array size is negative|.*m2_second_input.*)$",
                                 r.stderr, re.M):
                ln, col = int(m.group(2)), int(m.group(3))
                pos = sum(len(x) + 1 for x in lines[:ln - 1]) + col - 1
                name, args = call_args(text, pos)
                which = [i for i in byte_inputs(name or "")
                         if (i == 2 and "_3D_" in name) == ("m2_second_input" in m.group(4))]
                for i in which:
                    if i < len(args) and not CHAR.match(args[i]):
                        rows.append((os.path.relpath(src, REPO), ln, name, args[i]))
    for row in dict.fromkeys(rows):
        print("%s:%d  %s: %s" % row)
    print("%d call(s) give a wider value to a byte axis" % len(dict.fromkeys(rows)))


if __name__ == "__main__":
    main()
