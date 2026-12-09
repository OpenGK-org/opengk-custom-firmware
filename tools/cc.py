"""C modules: compile firmware/**/*.c to A166 modules for the asw link.

openc166's C compiler (Clang with a C166 back end, openc166-llvm) writes A166
assembly; the build feeds it into the same link as the .a66 modules, so
layout.txt, the near-reference check, the checksums and the A2L treat a C
module like any other.

Toolchain:
  C166_CLANG         the C166 clang (default: build/tools/c166-clang/bin/clang,
                     then `clang` on PATH)
  OPENC166_RUNTIME   openc166's runtime/ (default: next to clang,
                     <prefix>/share/openc166/runtime); only its headers are used

What a C module may contain is limited (checked after compiling, see check()):
  - code only: no variables or constants of its own (RAM variables are the
    fixed-address ones in zone_syms.h, calibration is in cal.h). The compiler
    addresses near data through the application's DPPs (NOF, layout.ASW_DPP),
    but nothing initialises C RAM (the startup is the OEM's) and no flash
    page that a DPP holds has room for near constants;
  - no calls into the C runtime (___udivsi3 ...): it isn't linked yet, but
    for the helpers the firmware itself has (FIRMWARE_RT: ___c166_icall in
    asw/rt/rt_icall.a66);
  - interrupt functions only as `_interrupt(-1)` (no vector of their own:
    the vectors are the bootloader's and the page-28H trampolines') that
    either use no general register at all or switch to a bank of their own
    (`_using`) and use no stack there. The firmware's handlers keep scratch
    values in R0 (in register banks that overlap, without a stack), so a
    handler can't save registers on, or copy, the interrupted R0; the
    compiler copies it into the new bank (`MOV DPP3:<bank>, R0` before
    `SCXT CP`) exactly when the handler needs a stack (openc166-llvm
    0.2.47), so that line is refused (see docs/c-migration.md, interrupt
    handlers).
"""
import os
import re
import shutil
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FW = os.path.join(REPO, "firmware")
GEN_INC = os.path.join(REPO, "build", "gen", "include")
OUT = os.path.join(REPO, "build", "c")

CFLAGS = [
    "--target=c166", "-mabi=small", "-Os", "-std=c99",
    "-ffreestanding", "-fno-builtin", "-nostdlibinc",
    "-Wall", "-Wextra", "-Werror",
    "-fno-ident",
    # jump tables for switch (openc166-llvm 0.2.49 puts each in its function's
    # own section, after it: DW SOF entries, read with EXTS #SEG / [Ri+#SOF]),
    # but no switch lookup tables: they are constants of the module's own
    "-mllvm", "-switch-to-lookup=false",
]


class CError(Exception):
    pass


def has_c166(cc):
    try:
        r = subprocess.run([cc, "-print-targets"], capture_output=True, text=True)
    except OSError:
        return False
    return any(line.split()[:1] == ["c166"] for line in r.stdout.splitlines())


def clang():
    """the C166 clang, or None. One on PATH counts only if it has the C166 target."""
    c = os.environ.get("C166_CLANG")
    if c:
        return c
    fetched = os.path.join(REPO, "build", "tools", "c166-clang", "bin", "clang")
    if os.path.exists(fetched):
        return fetched
    c = shutil.which("clang")
    return c if c and has_c166(c) else None


# the C of each link unit: the application's (asw/, custom/) and the bootloader's
# (bsw/, linked with bootloader.a66 by layout.link_boot)
ASW_TOPS = ("asw", "custom")
BOOT_TOPS = ("bsw",)


def sources(tops=ASW_TOPS):
    out = []
    for top in tops:
        for d, _, files in os.walk(os.path.join(FW, top)):
            out += [os.path.join(d, f) for f in files if f.endswith(".c")]
    return sorted(out)


def version(cc):
    r = subprocess.run([cc, "--version"], capture_output=True, text=True)
    return r.stdout.split("\n", 1)[0]


# C runtime helpers the firmware defines itself (an indirect call: far to R5:R4)
FIRMWARE_RT = {"___c166_icall"}

SECTION_RE = re.compile(r"^([\w?]+)\tSECTION\t(.*)$", re.M)
EXTRN_RE = re.compile(r"^\tEXTRN\t([\w?]+)\s*:", re.M)
TASK_RE = re.compile(r"^([\w?]+)\?T\tPROC\tTASK$(.*?)^\1\?T\tENDP$", re.M | re.S)
R0_COPY_RE = re.compile(r"^\tMOV\tDPP3:\w+, R0\s*$")
SCXT_CP_RE = re.compile(r"^\tSCXT\tCP, #")
GPR_RE = re.compile(r"\b(?:R(?:1[0-5]|[0-9])|R[LH](?:1[0-5]|[0-9]))\b")


def check(rel, asm, runtime=FIRMWARE_RT):
    """the limits in the module docstring; returns [error message]."""
    errs = []
    code = [n for n, attrs in SECTION_RE.findall(asm) if attrs.startswith("CODE")]
    data = [n for n, attrs in SECTION_RE.findall(asm) if not attrs.startswith("CODE")]
    if len(code) != 1:
        errs.append("%s: %d code sections (interrupt vectors?), expected 1" % (rel, len(code)))
    if data:
        errs.append("%s: defines data (%s); C modules can't have variables or constants of "
                    "their own yet (see the docstring of tools/cc.py)" % (rel, ", ".join(data)))
    for name, body in TASK_RE.findall(asm):
        code = [l.split(";")[0] for l in body.splitlines() if l.strip() and not l.lstrip().startswith(";")]
        if any(R0_COPY_RE.match(l) for l in code):
            errs.append("%s: interrupt function %s uses a stack (it copies the interrupted R0 into "
                        "its bank): a handler may not (tools/cc.py)" % (rel, name))
        elif not any(SCXT_CP_RE.match(l) for l in code):
            used = sorted({m for l in code for m in GPR_RE.findall(l)})
            if used:
                errs.append("%s: interrupt function %s uses %s without a bank of its own (_using): "
                            "a handler can't touch the interrupted registers (tools/cc.py)"
                            % (rel, name, ", ".join(used)))
    for name in EXTRN_RE.findall(asm):
        if name.startswith("___") and name not in runtime:
            errs.append("%s: needs the C runtime's %s, which isn't linked yet "
                        "(docs/compiler-issues.md)" % (rel, name))
    return errs


def compile_all(include_dirs, tops=ASW_TOPS):
    """compile every C module of a link unit (ASW_TOPS or BOOT_TOPS); returns
    [(layout name, generated .a66 path)], with the generated zone_syms_pub.a66
    (no code: not placed) when there is any.  The bootloader's C links against
    its own ___c166_icall (bsw/boot_icall.a66), not the application's: the
    application is erased while the bootloader programs."""
    srcs = sources(tops)
    if not srcs:
        return []
    cc = clang()
    if not cc:
        raise CError("firmware has C modules but no C166 clang: set C166_CLANG "
                     "(see docs/c-migration.md)")
    import gen_c_headers
    gen_c_headers.generate(GEN_INC)
    # FW: the shared headers by path, such as "asw/dtc/dtc.h"
    incs = ["-I" + GEN_INC, "-I" + FW] + ["-I" + d for d in include_dirs]
    out, errs = [], []
    for src in srcs:
        rel = os.path.relpath(src, FW).replace(os.sep, "/")
        dst = os.path.join(OUT, rel[:-2] + ".a66")
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        r = subprocess.run([cc] + CFLAGS + incs + ["-S", src, "-o", dst],
                           capture_output=True, text=True)
        if r.returncode != 0:
            errs.append(r.stderr.strip() or "%s: clang failed" % rel)
            continue
        errs += check(rel, open(dst, encoding="utf-8").read(), runtime=FIRMWARE_RT)
        out.append((rel, dst))
    if errs:
        raise CError("\n".join(errs))
    pub = gen_c_headers.public_module(GEN_INC)
    return out + [("gen/zone_syms_pub.a66", pub)]
