#!/usr/bin/env python3
"""Rename symbols across the sources: tools/rename_sym.py OLD NEW [OLD NEW ...]
or tools/rename_sym.py -f PAIRS (lines "old new", # comments).

Replaces whole words in firmware/ (.c .h .a66 .inc .txt), tests/diff/*.py,
tools/*.py, README.md and docs/ except the two logs (c-migration.md,
compiler-issues.md), which keep the names they were written with. A
renamed line in zone_syms.inc keeps its keyword's column. A function's
upper-case link name (__asm__("OLD")) is renamed with it where a C
declaration spells it (an assembly-only label has none), and a renamed
code label is added to tests/diff/renamed.txt, so the differential tests
find it in reference images built before the rename. Assembly equates
outside zone_syms.inc (bootloader.a66, boot_low.a66) keep their text but
not their column: realign them by hand.

Refuses (and changes nothing) if a new name is in use already or an old
one isn't found. Rebuild afterwards: the image and the A2L must not change.
"""
import json
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOGS = ("c-migration.md", "compiler-issues.md")
GLOBS = (("firmware", (".c", ".h", ".a66", ".inc", ".INC", ".txt")), ("tests/diff", (".py",)),
         ("tools", (".py",)), ("docs", (".md",)))


def files():
    out = [os.path.join(REPO, "README.md")]
    for top, exts in GLOBS:
        for d, _, names in os.walk(os.path.join(REPO, top)):
            out += [os.path.join(d, n) for n in names if n.endswith(exts) and n not in LOGS]
    return out


def word(name):
    # also the generated forms name__addr / name__near (zone_syms.h, cal.h)
    return re.compile(r"(?<![\w$])" + re.escape(name) + r"(?=__addr\b|__near\b|(?![\w$]))")


def main(argv):
    if argv[:1] == ["-f"]:
        pairs = [tuple(ln.split("#", 1)[0].split()) for ln in open(argv[1])]
        pairs = [p for p in pairs if p]
    else:
        pairs = list(zip(argv[0::2], argv[1::2]))
    if not pairs or any(len(p) != 2 for p in pairs):
        sys.exit(__doc__)
    labels = set()
    syms = os.path.join(REPO, "build", "out", "opengk01.syms.json")
    if os.path.exists(syms):
        labels = {k.upper() for k in json.load(open(syms))}
    texts = {p: open(p, errors="surrogateescape").read() for p in files()}
    given = list(pairs)
    # a function's link name goes with it, where a C declaration spells it
    pairs += [(a.upper(), b.upper()) for a, b in pairs
              if a.upper() != a and a.upper() in labels and any(word(a.upper()).search(t) for t in texts.values())]
    olds = {a.lower() for a, _ in pairs}
    bad = False
    for a, b in pairs:
        if b.lower() not in olds and any(re.search(word(b).pattern, t, re.I) for t in texts.values()):
            print("%s: in use already" % b)
            bad = True
        if not any(word(a).search(t) for t in texts.values()):
            print("%s: not found" % a)
            bad = True
    if bad:
        sys.exit(1)

    new = dict(pairs)
    for p, t in texts.items():
        n = t
        if os.path.basename(p) == "zone_syms.inc":
            def keep_column(m):
                if m.group(1) not in new:
                    return m.group(0)
                col = len(m.group(1)) + len(m.group(2))
                return new[m.group(1)] + " " * max(1, col - len(new[m.group(1)])) + m.group(3)
            n = re.sub(r"(?m)^(\w+)([ \t]+)(EQU|DEFA|DEFR|DEFB|DEFX)\b", keep_column, n)
        for a, b in pairs:
            n = word(a).sub(b, n)
        # an old name already in upper case (an L_ label) took its link name
        # with it: the link name stays upper case
        for a, b in given:
            n = n.replace('__asm__("%s")' % b, '__asm__("%s")' % b.upper())
        if n != t:
            open(p, "w", errors="surrogateescape").write(n)
            print(os.path.relpath(p, REPO))

    renamed = [(a, b) for a, b in given if a.upper() in labels]
    if renamed:
        with open(os.path.join(REPO, "tests", "diff", "renamed.txt"), "a") as f:
            for a, b in renamed:
                f.write("%s %s\n" % (a, b))
        print("tests/diff/renamed.txt: %d label(s) added" % len(renamed))


if __name__ == "__main__":
    main(sys.argv[1:])
