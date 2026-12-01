#!/usr/bin/env python3
"""What callers read after a function returns: registers, flags, MDL/MDH.

Before an assembly function is replaced by C, every caller has to be checked:
the C follows the TASKING convention (result in R4 or R4:R5, R6-R9 and R0
preserved, everything else, the flags and MDL/MDH free to change), while the
assembly may have preserved a register, returned something in the flags or in
MDL/MDH, or left a value that the caller then passes on. This tool does that
check for all call sites at once.

It parses every module of the asw link (firmware/asw, firmware/custom, the
generated C modules in build/c) and the bootloader, and runs a liveness
analysis over the whole program:

  - per instruction: which registers (byte halves: R4L, R4H), flags (C Z V N E)
    and MD registers (MDL, MDH) it reads and which it overwrites;
  - per function: what it reads on entry and what it overwrites on every path
    (so a call in the middle of a caller is modelled by its callee);
  - per call site: what is live after the call, that is, read on some path
    before being overwritten. A return passes on what the callers of the
    returning function read; a JMPS to a function is a call followed by a
    return.

Reported per function: the call sites, what each reads after the call and
where (the first reads on each path), and what the function itself reads on
entry. R0 (the user stack) is not tracked.

Limits: indirect calls (CALLI, the function pointers in DW tables) are not
followed, so a function whose address is taken may have callers this tool
can't see (it says so); a JMPI is assumed to reach the labels of its module
that appear in a DW table; an unknown callee (a numeric address, a bootloader
entry, rt_callfar_via_r5r4) is assumed to read R12-R15 and overwrite nothing;
a TRAP (software interrupt) neither reads nor writes anything.

Usage:
  tools/callers.py Div_U32_U16_Round [more names...]
  tools/callers.py --module asw/sys/sys_div.a66     every PUBLIC function in it
  tools/callers.py --expect R4 --module ...          leave R4 out of the details
  tools/callers.py -v NAME                           every call site, not only
                                                     the ones reading something
"""
import argparse
import collections
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FW = os.path.join(REPO, "firmware")
BUILD_C = os.path.join(REPO, "build", "c")

# ---------------------------------------------------------------- items

FLAGS = ("C", "Z", "V", "N", "E")
GPRS = tuple(f"R{n}{h}" for n in range(1, 16) for h in "LH")
ALL = frozenset(GPRS + FLAGS + ("MDL", "MDH"))
ARGS = frozenset(f"R{n}{h}" for n in range(12, 16) for h in "LH")

MDL_NAMES = {"MDL", "0FE0EH"}
MDH_NAMES = {"MDH", "MDH_FE0C", "0FE0CH"}
PSW_NAMES = {"PSW", "PSW_FF10", "0FF10H"}
PSW_BITS = {0: "N", 1: "C", 2: "V", 3: "Z", 4: "E"}


def word(n):
    return {f"R{n}L", f"R{n}H"} if n else set()


def num(s):
    s = s.strip().upper()
    if s.endswith("H"):
        return int(s[:-1], 16)
    return int(s, 0)


def operand_items(op):
    """items an operand names as a register (not memory it points to)."""
    o = op.strip().upper()
    m = re.fullmatch(r"R(\d+)", o)
    if m:
        return word(int(m[1]))
    m = re.fullmatch(r"R([LH])(\d)", o)
    if m:
        return {f"R{m[2]}{m[1]}"} if m[2] != "0" else set()
    if o in MDL_NAMES:
        return {"MDL"}
    if o in MDH_NAMES:
        return {"MDH"}
    if o in PSW_NAMES:
        return set(FLAGS)
    return set()


def bit_items(op):
    """the item holding a bit operand (R4.0FH, PSW.1, C ...)."""
    o = op.strip().upper()
    if o in FLAGS:
        return {o}
    m = re.fullmatch(r"([A-Z0-9_]+)\.(\w+)", o)
    if not m:
        return set()
    base, bit = m[1], num(m[2])
    r = re.fullmatch(r"R(\d+)", base)
    if r:
        return {f"R{r[1]}{'H' if bit >= 8 else 'L'}"} if r[1] != "0" else set()
    if base in PSW_NAMES:
        return {PSW_BITS[bit]} if bit in PSW_BITS else set()
    if base in MDL_NAMES:
        return {"MDL"}
    if base in MDH_NAMES:
        return {"MDH"}
    return set()


def address_items(op):
    """registers read to form a memory address: [R4], [R4+#d], [-R0] ..."""
    m = re.fullmatch(r"\[\s*-?\s*R(\d+)\s*\+?.*\]", op.strip().upper())
    return word(int(m[1])) if m else set()


def dst_items(op):
    return operand_items(op)


def src_items(op):
    return operand_items(op) | address_items(op)


CC_READS = {
    "UC": "", "Z": "Z", "EQ": "Z", "NZ": "Z", "NE": "Z",
    "V": "V", "NV": "V", "N": "N", "NN": "N",
    "C": "C", "NC": "C", "ULT": "C", "UGE": "C",
    "UGT": "CZ", "ULE": "CZ",
    "SLT": "NV", "SGE": "NV", "SGT": "ZNV", "SLE": "ZNV",
    "NET": "ZE",
}


def cc_items(op):
    o = op.strip().upper()
    if not o.startswith("CC_"):
        return None
    return set(CC_READS.get(o[3:], FLAGS))

# ---------------------------------------------------------------- parsing


class Insn:
    __slots__ = ("mod", "line", "text", "mn", "ops", "kind", "reads", "kills",
                 "target", "cond", "copy")

    def __init__(self, mod, line, text, mn, ops):
        self.mod, self.line, self.text, self.mn, self.ops = mod, line, text, mn, ops
        self.kind = "op"       # op, jump, call, tail, ret, reti, jmpi, data, stop
        self.reads, self.kills = set(), set()
        self.target = None     # label or function name (upper case)
        self.cond = False      # conditional jump: falls through too
        self.copy = ()         # register moves: (dst item, src item), read only if dst is live

    def __repr__(self):
        return f"{self.mod}:{self.line}: {self.text}"


def split_ops(s):
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "[":
            depth += 1
        elif ch == "]":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def strip_comment(s):
    q, out = None, ""
    for ch in s:
        if q:
            if ch == q:
                q = None
        elif ch in "'\"":
            q = ch
        elif ch == ";":
            break
        out += ch
    return out


def call_target(ops):
    """the name a CALLS/JMPS/CALLA/CALLR/JMPA... goes to (upper case), or None."""
    for op in reversed(ops):
        o = op.strip().upper()
        o = re.sub(r"^(SEG|SOF|NEAR|FAR)\s+", "", o)
        if o.startswith("CC_") or o.startswith("#") or o.startswith("["):
            continue
        if re.fullmatch(r"[A-Z_?][A-Z0-9_?]*", o) and o not in ("SEG", "SOF"):
            return o
        return None
    return None


MOVS = {"MOV", "MOVB", "MOVBZ", "MOVBS"}
ALU = {"ADD", "ADDB", "SUB", "SUBB", "AND", "ANDB", "OR", "ORB", "XOR", "XORB"}
ALU_C = {"ADDC", "ADDCB", "SUBC", "SUBCB"}
CMPS = {"CMP", "CMPB"}
CMPID = {"CMPI1", "CMPI2", "CMPD1", "CMPD2"}
UNARY = {"NEG", "NEGB", "CPL", "CPLB"}
SHIFTS = {"SHL", "SHR", "ASHR", "ROL", "ROR"}
NOTHING = {"NOP", "SRVWDT", "SRST", "DISWDT", "EINIT", "IDLE", "PWRDN", "DB", "DW",
           "DS", "DSB", "DSW", "DDW"}
EXTS = {"EXTP", "EXTS", "EXTR", "EXTPR", "EXTSR", "ATOMIC"}
DIRECTIVES = {"SECTION", "ENDS", "PUBLIC", "EXTERN", "EXTRN", "END", "PROC", "ENDP",
              "ASSUME", "REGDEF", "EQU", "DEFR", "BIT", "LIT", "SET", "GLOBAL",
              "ORG", "EVEN", "LABEL", "DGROUP", "CGROUP", "TYPEDEC", "SSKDEF"}


def decode(ins):
    mn, ops = ins.mn, ins.ops
    r, k = ins.reads, ins.kills
    o0 = ops[0] if ops else ""
    o1 = ops[1] if len(ops) > 1 else ""
    if mn in MOVS:
        d, sr = sorted(dst_items(o0)), sorted(operand_items(o1))
        if d and sr:
            if mn == "MOVBZ":
                pairs = [(x, sr[0]) for x in d if x.endswith("L") or x == "MDL"]
            elif len(d) == len(sr):
                pairs = list(zip(d, sr))
            else:
                pairs = [(x, y) for x in d for y in sr]
            ins.copy = tuple(pairs)
            r |= address_items(o1)
        else:
            r |= src_items(o1)
        r |= address_items(o0)
        k |= dst_items(o0) | {"E", "Z", "N"}
    elif mn in ALU or mn in ALU_C or mn in CMPID:
        r |= src_items(o0) | src_items(o1)
        if mn in ALU_C:
            r.add("C")
        k |= dst_items(o0) | set(FLAGS)
    elif mn in CMPS:
        r |= src_items(o0) | src_items(o1)
        k |= set(FLAGS)
    elif mn in UNARY:
        r |= src_items(o0)
        k |= dst_items(o0) | set(FLAGS)
    elif mn in SHIFTS:
        r |= src_items(o0) | src_items(o1)
        k |= dst_items(o0) | set(FLAGS)
    elif mn == "PRIOR":
        r |= src_items(o1)
        k |= dst_items(o0) | set(FLAGS)
    elif mn in ("MUL", "MULU"):
        r |= src_items(o0) | src_items(o1)
        k |= {"MDL", "MDH"} | set(FLAGS)
    elif mn in ("DIV", "DIVU"):
        r |= src_items(o0) | {"MDL"}
        k |= {"MDL", "MDH"} | set(FLAGS)
    elif mn in ("DIVL", "DIVLU"):
        r |= src_items(o0) | {"MDL", "MDH"}
        k |= {"MDL", "MDH"} | set(FLAGS)
    elif mn in ("BSET", "BCLR"):
        k |= set(FLAGS)
    elif mn in ("BMOV", "BMOVN"):
        r |= bit_items(o1)
        k |= set(FLAGS)
    elif mn in ("BAND", "BOR", "BXOR", "BCMP"):
        r |= bit_items(o0) | bit_items(o1)
        k |= set(FLAGS)
    elif mn in ("BFLDL", "BFLDH"):
        k |= set(FLAGS)
    elif mn == "PUSH":
        r |= src_items(o0)
    elif mn == "POP":
        k |= dst_items(o0) | {"E", "Z", "N"}
    elif mn == "SCXT":
        r |= src_items(o0) | src_items(o1)
        k |= dst_items(o0)
    elif mn in EXTS:
        r |= src_items(o0)
    elif mn in ("JMPR", "JMPA", "JMP"):
        cc = cc_items(o0)
        r |= cc or set()
        ins.kind, ins.target = "jump", call_target(ops)
        ins.cond = bool(cc)
    elif mn in ("JB", "JNB", "JBC", "JNBS"):
        r |= bit_items(o0)
        ins.kind, ins.target, ins.cond = "jump", call_target(ops), True
    elif mn == "JMPS":
        ins.kind, ins.target = "tail", call_target(ops)
    elif mn == "JMPI":
        cc = cc_items(o0)
        r |= (cc or set()) | address_items(o1) | src_items(o1)
        ins.kind, ins.cond = "jmpi", bool(cc)
    elif mn in ("CALLS", "CALLA", "CALLR", "CALL"):
        cc = cc_items(o0)
        r |= cc or set()
        ins.kind, ins.target, ins.cond = "call", call_target(ops), bool(cc)
    elif mn == "CALLI":
        cc = cc_items(o0)
        r |= (cc or set()) | address_items(o1) | src_items(o1)
        ins.kind = "call"
    elif mn == "TRAP":
        pass        # a software interrupt: the handler preserves what it uses
    elif mn in ("RET", "RETS", "RETP"):
        ins.kind = "ret"
        if mn == "RETP":
            k |= dst_items(o0)
    elif mn == "RETI":
        ins.kind = "reti"
    elif mn in ("DB", "DW", "DS", "DSB", "DSW", "DDW"):
        ins.kind = "data"
    elif mn in NOTHING:
        pass
    else:
        ins.kind = "stop"      # unknown: don't guess


LABEL = re.compile(r"^([A-Za-z_?][\w?]*)\s*:(?!=)\s*(.*)$")


class Module:
    def __init__(self, name, path):
        self.name, self.path = name, path
        self.insns = []            # Insn
        self.labels = {}           # NAME -> insn index
        self.label_at = collections.defaultdict(list)
        self.display = {}          # NAME -> name as written
        self.public = set()
        self.dw_refs = set()       # names referenced from DW tables / #SOF
        self.far_ptrs = {}         # address -> NAME, from 'DW SOF x, SEG x ; 0xA0424' 
        self.aliases = {}          # NAME -> LABEL, from 'NAME EQU LABEL' (C aliases)


def parse(name, path):
    m = Module(name, path)
    pending = []
    with open(path, encoding="latin-1") as f:
        for lineno, raw in enumerate(f, 1):
            fp = re.match(r"\s*DW\s+SOF\s+([\w?]+)\s*,\s*SEG\s+\1\s*;\s*0x([0-9A-Fa-f]+)", raw)
            if fp:
                m.far_ptrs[int(fp[2], 16)] = fp[1].upper()
            hdr = re.match(r"; =+ ([\w?]+)\s+\(@0x", raw) if name.startswith("bsw/") else None
            if hdr:        # boot_low's functions are named only by their header
                pending.append(hdr[1].upper())
                m.display.setdefault(hdr[1].upper(), hdr[1])
            s = strip_comment(raw).rstrip()
            if not s.strip() or s.lstrip().startswith("$"):
                continue
            lm = LABEL.match(s)
            if lm:
                pending.append(lm[1].upper())
                m.display.setdefault(lm[1].upper(), lm[1])
                s = lm[2]
                if not s.strip():
                    continue
                s = " " + s
            if not s[0].isspace():
                # 'NAME EQU ...', 'NAME SECTION ...', 'NAME?F PROC FAR'
                parts = s.split(None, 2)
                if len(parts) > 2 and parts[1].upper() == "EQU" and \
                        re.fullmatch(r"[A-Za-z_?][\w?]*", parts[2].strip()):
                    m.aliases[parts[0].upper()] = parts[2].strip().upper()   # a C alias
                if len(parts) > 1 and parts[1].upper() in DIRECTIVES:
                    continue
            parts = s.strip().split(None, 1)
            mn = parts[0].upper()
            rest = parts[1] if len(parts) > 1 else ""
            if mn in ("PUBLIC", "GLOBAL"):
                m.public |= {p.strip().upper() for p in rest.split(",") if p.strip()}
                continue
            if mn in DIRECTIVES:
                continue
            ops = split_ops(rest)
            if mn not in ("CALLS", "CALLA", "CALLR", "CALL", "JMPS", "JMPA", "JMPR", "JMP"):
                for ref in re.findall(r"\bSOF\s+([A-Za-z_?][\w?]*)", rest, re.I):
                    m.dw_refs.add(ref.upper())
            ins = Insn(name, lineno, s.strip(), mn, ops)
            decode(ins)
            idx = len(m.insns)
            for lab in pending:
                m.labels[lab] = idx
                m.label_at[idx].append(lab)
            pending = []
            m.insns.append(ins)
    for a, target in m.aliases.items():
        if target in m.labels and a not in m.labels:
            m.labels[a] = m.labels[target]
            m.label_at[m.labels[target]].append(a)
    return m


def boot_data():
    """page-0 bytes the boot_low listing gives as '; data @0xADDR' + DB, the
    bootloader's function addresses ('; ======== NAME  (@0x890b2)'), and the
    EQU values of zone_syms.inc: enough to follow the far pointers in page 0."""
    mem, funcs, equ = {}, {}, {}
    for name in ("boot_low.a66", "bootloader.a66"):
        addr = None
        with open(os.path.join(FW, "bsw", name), encoding="latin-1") as f:
            for raw in f:
                h = re.match(r"; =+ (\w+)\s+\(@0x([0-9a-fA-F]+)\)", raw)
                if h:
                    funcs[int(h[2], 16)] = h[1].upper()
                d = re.match(r"\s*; data @0x([0-9a-fA-F]+)", raw)
                if d:
                    addr = int(d[1], 16)
                    continue
                b = re.match(r"\s*DB\s+([0-9A-Fa-fH, ]+?)\s*(;.*)?$", raw)
                if b and addr is not None:
                    for v in b[1].split(","):
                        mem[addr] = num(v)
                        addr += 1
                    continue
                if raw.strip() and not raw.lstrip().startswith(";"):
                    addr = None
    with open(os.path.join(FW, "inc", "zone_syms.inc"), encoding="latin-1") as f:
        for raw in f:
            e = re.match(r"(\w+)\s+EQU\s+([0-9A-Fa-f]+H)\b", raw)
            if e:
                equ[e[1].upper()] = num(e[2])
    return mem, funcs, equ


def load_modules():
    mods = []
    for sub in ("asw", "custom", "bsw"):
        for p in sorted(glob.glob(os.path.join(FW, sub, "**", "*.a66"), recursive=True)):
            mods.append(parse(os.path.relpath(p, FW), p))
    for p in sorted(glob.glob(os.path.join(BUILD_C, "**", "*.a66"), recursive=True)):
        rel = os.path.relpath(p, BUILD_C)
        mods.append(parse(rel[:-4] + ".c", p))
    return mods

# ---------------------------------------------------------------- analysis


class Program:
    def __init__(self, mods):
        self.mods = mods
        self.modmap = {m.name: m for m in mods}
        self.public = {}                       # NAME -> (mod, idx)
        for m in mods:
            for n in m.public:
                if n in m.labels and n not in self.public:
                    self.public[n] = (m, m.labels[n])
        self.boot_mem, self.boot_funcs, self.equ = boot_data()
        self.taken = set()
        self.far_ptrs = {}
        for m in mods:
            self.taken |= m.dw_refs
            self.far_ptrs.update(m.far_ptrs)
        # resolve targets; collect function entries
        self.entries = set()                   # (mod name, idx)
        self.callsites = collections.defaultdict(list)    # fn key -> [(mod, i)]
        self.fname = {}                        # fn key -> display name
        for m in mods:
            for n in m.public:
                if n in m.labels:
                    self.add_entry(m, m.labels[n], n)
            for n in m.dw_refs:
                if n in m.labels:
                    self.add_entry(m, m.labels[n], n)
        for m in mods:
            for i, ins in enumerate(m.insns):
                if ins.kind in ("call", "tail") or (ins.kind == "jump" and ins.target
                                                    and ins.target not in m.labels):
                    if ins.kind == "jump":
                        ins.kind = "tail" if not ins.cond else "ctail"
                    if ins.target == "RT_CALLFAR_VIA_R5R4":
                        ins.target = self.far_target(m, i)
                    key = self.resolve(m, ins.target)
                    ins.target = key
                    if key:
                        self.add_entry(*key_loc(self, key), None)
                        self.callsites[key].append((m, i))
        for m in mods:
            self.mark_saves(m)
        self.succ = {}
        for m in mods:
            jmpi = [m.labels[n] for n in m.dw_refs if n in m.labels]
            for i, ins in enumerate(m.insns):
                s = []
                if ins.kind in ("op", "call") or ins.cond:
                    if i + 1 < len(m.insns):
                        s.append(i + 1)
                if ins.kind == "jump" and ins.target in m.labels:
                    s.append(m.labels[ins.target])
                if ins.kind == "jmpi":
                    s += jmpi
                self.succ[(m.name, i)] = s
        self.owners = collections.defaultdict(set)   # (mod, idx of ret) -> fn keys
        for key in self.entries:
            mname, start = key
            seen, todo = set(), [start]
            while todo:
                i = todo.pop()
                if i in seen:
                    continue
                seen.add(i)
                ins = self.modmap[mname].insns[i]
                if ins.kind in ("ret", "tail", "ctail"):
                    self.owners[(mname, i)].add(key)
                todo += self.succ[(mname, i)]
        self.reads_in = {k: frozenset() for k in self.entries}
        self.must = {k: ALL for k in self.entries}
        self.ret_live = {k: frozenset() for k in self.entries}

    def far_target(self, m, i):
        """the function an rt_callfar_via_r5r4 call reaches when R4 was just
        loaded from a far pointer table entry (MOV R4,DPP1:0A0424H)."""
        for j in range(i - 1, max(i - 4, -1), -1):
            x = m.insns[j]
            if j + 1 in m.label_at and j + 1 <= i:
                break
            if x.mn == "MOV" and x.ops and x.ops[0].strip().upper() == "R4":
                src = x.ops[1].strip().upper()
                a = re.fullmatch(r"DPP1:0?([0-9A-F]+)H", src)
                if a:
                    return self.far_ptrs.get(int(a[1], 16))
                # EXTP #0 then MOV R4,sym: a far pointer in the bootloader's page 0
                p = self.equ.get(src)
                if p is not None and p < 0x4000 and all(p + n in self.boot_mem for n in range(4)):
                    mem = self.boot_mem
                    off = mem[p] | mem[p + 1] << 8
                    seg = mem[p + 2] | mem[p + 3] << 8
                    return self.boot_funcs.get(seg << 16 | off)
                return None
        return None

    def mark_saves(self, m):
        """register saves in a prologue and restores before a return are not
        reads and writes: the function preserves those registers."""
        def save(x):
            return (x.mn == "PUSH" or (x.mn == "MOV" and len(x.ops) == 2 and
                    re.fullmatch(r"\[\s*-\s*R0\s*\]", x.ops[0]))) and \
                re.fullmatch(r"R\d+", x.ops[-1].strip().upper() if x.mn == "MOV" else x.ops[0].strip().upper())

        def restore(x):
            return (x.mn == "POP" or (x.mn == "MOV" and len(x.ops) == 2 and
                    re.fullmatch(r"\[\s*R0\s*\+\s*\]", x.ops[1]))) and \
                re.fullmatch(r"R\d+", x.ops[0].strip().upper())

        starts = {idx for (mn, idx) in self.entries if mn == m.name}
        for i in starts:
            j = i
            while j < len(m.insns) and save(m.insns[j]) and (j == i or j not in m.label_at):
                m.insns[j].reads = set()
                j += 1
        for i, x in enumerate(m.insns):
            if x.kind == "ret":
                j = i - 1
                while j >= 0 and restore(m.insns[j]) and (j + 1) not in m.label_at:
                    m.insns[j].kills -= operand_items(m.insns[j].ops[0])
                    j -= 1

    def add_entry(self, m, idx, name):
        key = (m.name, idx)
        self.entries.add(key)
        if key not in self.fname:
            name = name or (m.label_at[idx][0] if m.label_at[idx] else None)
            self.fname[key] = m.display.get(name, name) if name else f"{m.name}:{idx}"

    def resolve(self, m, name):
        if not name:
            return None
        if name in m.labels:
            return (m.name, m.labels[name])
        if name in self.public:
            pm, idx = self.public[name]
            return (pm.name, idx)
        for bm in self.mods:       # the bootloader's labels (its own link, not PUBLIC)
            if bm.name.startswith("bsw/") and name in bm.labels:
                return (bm.name, bm.labels[name])
        return None

    def callee_summary(self, key):
        if key is None:
            return ARGS, frozenset()
        return self.reads_in[key], self.must[key]

    # -- pass A: entry reads (nothing live at return) and must-writes
    def summaries(self):
        for _ in range(50):
            changed = False
            for m in self.mods:
                live = self.liveness(m, ret_live=lambda i: frozenset())
                for key in self.entries:
                    if key[0] == m.name:
                        v = live[key[1]][0]
                        if v != self.reads_in[key]:
                            self.reads_in[key], changed = v, True
            for key in self.entries:
                v = self.must_writes(key)
                if v != self.must[key]:
                    self.must[key], changed = v, True
            if not changed:
                return
        print("warning: summaries did not converge", file=sys.stderr)

    def must_writes(self, key):
        mname, start = key
        m = self.modmap[mname]
        state = {start: frozenset()}
        todo = [start]
        result = None
        while todo:
            i = todo.pop()
            w = state[i]
            ins = m.insns[i]
            if ins.kind in ("call", "tail", "ctail"):
                w = w | self.callee_summary(ins.target)[1]
            w = w | ins.kills
            if ins.kind in ("ret", "tail", "ctail"):
                result = w if result is None else result & w
            if ins.kind in ("ret", "tail"):
                continue
            for s in self.succ[(mname, i)]:
                if s in state:
                    nw = state[s] & w
                    if nw != state[s]:
                        state[s] = nw
                        todo.append(s)
                else:
                    state[s] = w
                    todo.append(s)
        return frozenset(result) if result is not None else ALL

    def liveness(self, m, ret_live):
        """[(live_in, live_out)] per instruction of m."""
        n = len(m.insns)
        lin = [frozenset()] * n
        lout = [frozenset()] * n
        changed = True
        while changed:
            changed = False
            for i in range(n - 1, -1, -1):
                ins = m.insns[i]
                out = frozenset()
                for s in self.succ[(m.name, i)]:
                    out |= lin[s]
                if ins.kind == "data" or ins.kind == "stop":
                    inn = frozenset()
                elif ins.kind == "reti":
                    inn = frozenset()
                elif ins.kind in ("ret",):
                    out = ret_live(i)
                    inn = (out - ins.kills) | ins.reads
                elif ins.kind in ("tail", "ctail"):
                    after = ret_live(i)
                    rd, mw = self.callee_summary(ins.target)
                    inn = rd | (after - mw) | ins.reads
                    if ins.kind == "ctail":
                        inn |= out
                    out = after if ins.kind == "tail" else out | after
                elif ins.kind == "call":
                    rd, mw = self.callee_summary(ins.target)
                    inn = rd | (out - mw) | ins.reads
                else:
                    inn = (out - ins.kills) | ins.reads
                    if ins.copy:
                        inn |= {sr for d, sr in ins.copy if d in out}
                if inn != lin[i] or out != lout[i]:
                    lin[i], lout[i] = frozenset(inn), frozenset(out)
                    changed = True
        return list(zip(lin, lout))

    # -- pass B: what callers read after each function returns
    def callers_read(self):
        for _ in range(100):
            changed = False
            new = collections.defaultdict(frozenset)
            self.live = {}
            for m in self.mods:
                def rl(i, m=m):
                    v = frozenset()
                    for k in self.owners.get((m.name, i), ()):
                        v |= self.ret_live[k]
                    return v
                live = self.liveness(m, rl)
                self.live[m.name] = live
                for i, ins in enumerate(m.insns):
                    if ins.target and ins.kind in ("call", "tail", "ctail"):
                        after = live[i][1] if ins.kind == "call" else rl(i)
                        new[ins.target] |= after
            for k in self.entries:
                if new[k] != self.ret_live[k]:
                    self.ret_live[k], changed = new[k], True
            if not changed:
                return
        print("warning: caller liveness did not converge", file=sys.stderr)

    def after_call(self, m, i):
        ins = m.insns[i]
        if ins.kind == "call":
            return self.live[m.name][i][1]
        v = frozenset()
        for k in self.owners.get((m.name, i), ()):
            v |= self.ret_live[k]
        return v

    def explain(self, m, i, items, limit=3):
        """where items live after the call at m.insns[i] are first read:
        {item: [(text, fn key or None)]}; a fn key means the item is returned
        to that function's callers."""
        out = collections.defaultdict(list)
        ins = m.insns[i]
        if ins.kind in ("tail", "ctail"):
            for k in self.owners.get((m.name, i), ()):
                for it in items & self.ret_live[k]:
                    out[it].append((f"{m.name}:{ins.line} {ins.text}", k))
            return out
        return self.first_reads(m, self.succ[(m.name, i)], items, limit, out)

    def first_reads(self, m, starts, items, limit=3, out=None):
        out = collections.defaultdict(list) if out is None else out
        for item0 in items:
            seen, todo = set(), [(j, item0) for j in starts]
            while todo and len(out[item0]) < limit:
                j, item = todo.pop(0)
                if (j, item) in seen:
                    continue
                seen.add((j, item))
                x = m.insns[j]
                where = f"{m.name}:{x.line} {x.text}"
                if x.kind in ("call", "tail", "ctail"):
                    rd, mw = self.callee_summary(x.target)
                    if item in x.reads or item in rd:
                        if x.target:
                            how = f"read by {self.fname[x.target]}"
                        elif item in x.reads:
                            how = "read"
                        else:
                            how = "unknown callee: assumed to read R12-R15"
                        out[item0].append((f"{where}  ({how})", None))
                        continue
                    if item in mw:
                        continue
                    if x.kind in ("tail", "ctail"):
                        for k in self.owners.get((m.name, j), ()):
                            if item in self.ret_live[k]:
                                out[item0].append((where, k))
                        if x.kind == "tail":
                            continue
                elif item in x.reads:
                    out[item0].append((where, None))
                    continue
                elif x.kind == "ret":
                    for k in self.owners.get((m.name, j), ()):
                        if item in self.ret_live[k]:
                            out[item0].append((where, k))
                    continue
                elif x.kind in ("reti", "data", "stop"):
                    continue
                else:
                    moved = [d for d, sr in x.copy if sr == item]
                    if moved:
                        nxt = self.succ[(m.name, j)]
                        todo += [(n, d) for d in moved for n in nxt]
                    if item in x.kills:
                        continue
                todo += [(n, item) for n in self.succ[(m.name, j)]]
        return out

    def trace(self, m, i, items, depth=6, seen=None):
        """the reads behind explain(), following returns up to the callers:
        {(path, text): items}; path names the functions returned through."""
        seen = set() if seen is None else seen
        res = collections.defaultdict(set)
        for item, hits in self.explain(m, i, items).items():
            for text, k in hits:
                if k is None:
                    res[("", text)].add(item)
                    continue
                if (k, item) in seen:
                    continue
                if depth == 0:
                    res[("", text + f"  (returned to the callers of {self.fname[k]}; not followed)")].add(item)
                    continue
                seen.add((k, item))
                for cm, ci in self.callsites.get(k, []):
                    if item in self.after_call(cm, ci):
                        for (path, t), its in self.trace(cm, ci, {item}, depth - 1, seen).items():
                            p = self.fname[k] + (" > " + path if path else "")
                            res[(p, t)] |= its
        return res


def key_loc(prog, key):
    return prog.modmap[key[0]], key[1]

# ---------------------------------------------------------------- report


def fmt(items):
    items = set(items)
    out = []
    for n in range(1, 16):
        lo, hi = f"R{n}L", f"R{n}H"
        if lo in items and hi in items:
            out.append(f"R{n}")
        elif lo in items:
            out.append(f"RL{n}" if n < 8 else lo)
        elif hi in items:
            out.append(f"RH{n}" if n < 8 else hi)
    out += [f for f in ("MDL", "MDH") if f in items]
    fl = "".join(f for f in FLAGS if f in items)
    if fl:
        out.append(f"flags {fl}")
    return " ".join(out) or "-"


def parse_items(spec):
    s = set()
    for t in re.split(r"[ ,]+", spec.strip()):
        if not t:
            continue
        u = t.upper()
        if u in FLAGS or u in ("MDL", "MDH"):
            s.add(u)
        elif u == "FLAGS":
            s |= set(FLAGS)
        else:
            s |= operand_items(u) or {u}
    return s


def owner_name(prog, m, i):
    best = None
    for k in prog.entries:
        if k[0] == m.name and k[1] <= i and (best is None or k[1] > best[1]):
            best = k
    return prog.fname.get(best, "?") if best else "?"


CALLEE_SAVED = frozenset(f"R{n}{h}" for n in range(6, 10) for h in "LH")


def report(prog, key, expect, verbose, entry=False):
    m, idx = key_loc(prog, key)
    name = prog.fname[key]
    sites = prog.callsites.get(key, [])
    print(f"== {name}  ({m.name}:{m.insns[idx].line})")
    mods = {s[0].name for s in sites}
    print(f"   reads on entry: {fmt(prog.reads_in[key])}")
    if entry:
        by = collections.defaultdict(set)
        for item, hits in prog.first_reads(m, [idx], prog.reads_in[key]).items():
            for text, k in hits:
                if k is None:
                    by[text].add(item)
        for text, its in sorted(by.items()):
            print(f"       {fmt(its):<12} {text}")
    print(f"   {len(sites)} call sites in {len(mods)} modules; "
          f"callers read after it: {fmt(prog.ret_live[key])}")
    if name in prog.taken:
        print("   address taken (DW table / #SOF): callers through it are not seen")
    shown = 0
    for sm, i in sorted(sites, key=lambda s: (s[0].name, s[1])):
        after = prog.after_call(sm, i) - expect
        if not after and not verbose:
            continue
        shown += 1
        ins = sm.insns[i]
        print(f"   {sm.name}:{ins.line}  in {owner_name(prog, sm, i)}: {ins.text}"
              f"{'  (tail)' if ins.kind != 'call' else ''}  -> {fmt(after)}")
        for (path, text), its in sorted(prog.trace(sm, i, after).items()):
            via = f"after returning from {path}: " if path else ""
            print(f"       {fmt(its):<12} {via}{text}")
    if shown == 0 and sites:
        print(f"   no call site reads anything beyond {fmt(expect)}")
    print()


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--module", action="append", default=[],
                    help="every PUBLIC function of this module (path under firmware/)")
    ap.add_argument("--expect", default="",
                    help="items the replacement returns, left out of the details (R4, RL4 ...)")
    ap.add_argument("-v", "--verbose", action="store_true",
                    help="list every call site")
    ap.add_argument("--entry", action="store_true",
                    help="say where the function reads what it reads on entry")
    ap.add_argument("--all", action="store_true",
                    help="also R6-R9, which a C replacement preserves")
    a = ap.parse_args()
    prog = Program(load_modules())
    prog.summaries()
    prog.callers_read()
    expect = frozenset(parse_items(a.expect)) | (frozenset() if a.all else CALLEE_SAVED)
    keys = []
    for mod in a.module:
        m = prog.modmap.get(mod)
        if not m:
            sys.exit(f"no module {mod}")
        keys += sorted((m.name, m.labels[n]) for n in m.public if n in m.labels)
    for n in a.names:
        k = prog.public.get(n.upper())
        if k:
            keys.append((k[0].name, k[1]))
            continue
        found = [(m.name, m.labels[n.upper()]) for m in prog.mods if n.upper() in m.labels]
        if not found:
            sys.exit(f"no function {n}")
        keys += found
    if not keys:
        ap.error("name a function or a --module")
    for k in dict.fromkeys(keys):
        report(prog, k, expect, a.verbose, a.entry)


if __name__ == "__main__":
    main()
