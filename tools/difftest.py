#!/usr/bin/env python3
"""Differential tests: run a function in two firmware images and compare what it did.

A rewrite (assembly to C, say) is checked by calling the old and the new version
of a function in openc166's simulator from the same state, many times with
random inputs, and comparing the results: return registers, callee-saved
registers, and every byte of RAM. The reference is normally the image built from
the commit before the rewrite (built once into build/ref/<commit>/).

The new image is booted on the simulated 5WY19 board until the boot code has
set up the bus (XPERCON, chip selects, DPPs, stack registers); that state is
kept as a snapshot. The reference starts from the same snapshot with its own
flash written over it: by then the application runs and calls the bootloader,
and once the bootloader differs between the images (Phase 4) booting each on
its own leaves the timers, a transfer under way and the interrupt requests
raised at different points. A call then:

  - restores the snapshot, disables interrupts, freezes the watchdog;
  - sets the application's DPPs (DPP0 = 24h, DPP1 = 28h, DPP2 = 25h, DPP3 = 3),
    the register bank (CP = 0F206H), the system stack (SP = 0F2C4H) and the user
    stack (R0 = 0F376H);
  - fills the compared RAM with the same random bytes in both images, then
    applies the test's own inputs (memory and registers);
  - pushes a return address that points at a breakpoint and jumps to the
    function (a far call: it must end with RETS);
  - runs until the breakpoint, or fails after `max_instructions`.

Compared afterwards: the registers the test names in `returns`, R0 and R6-R9
(TASKING's callee-saved), any registers in `preserves`, and RAM 0C000H-0FDFFH
except the stacks (0F200H-0F37FH) and the register bank; of that range, only
the RAM (0C000H-0D7FFH, 0E000H-0E7FFH, 0F200H-0FDFFH), not the ESFRs between. Calibration and code
stay as each image has them (`cal` inputs write into both).

Test files are Python modules in tests/diff/, each defining:

  REF = "f7748aa"                      reference commit (or an image path)
  TESTS = [Case(...), ...]             see Case below

Usage:
  tools/difftest.py                    every test file in tests/diff/
  tools/difftest.py tests/diff/x.py    one file
  tools/difftest.py --runs 100         fewer random runs
  tools/difftest.py --new IMG          compare against another image than build/out
  tools/difftest.py -j 4               four test files at a time (one process each),
                                       the files with the most runs first

A file's report is printed when the file is done, so with -j the files come
in the order they finish. The results don't depend on -j: each case's random
inputs come from the seed, the file name and the function name.
"""
import argparse
import dataclasses
import glob
import importlib.util
import hashlib
import json
import os
import random
import re
import shutil
import subprocess
import sys
import tarfile
import io
from typing import Callable, Dict, List, Optional, Tuple

import openc166
from openc166 import sim

from layout import ASW_DPP

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)


def _renames():
    """tests/diff/renamed.txt: "old new" per line, the labels renamed since a
    reference was built. A reference image without a label is asked for its
    old name (and that one's, if it was renamed twice)."""
    old = {}
    path = os.path.join(REPO, "tests", "diff", "renamed.txt")
    if os.path.exists(path):
        for line in open(path):
            f = line.split("#", 1)[0].split()
            if len(f) == 2:
                old[f[1].upper()] = f[0].upper()
    return old


RENAMED = _renames()
BOOT_INSTRUCTIONS = 1_000_000      # well past the bus setup of the boot code

# The RAM the application uses (C167CS on the 5WY19 board): XRAM2, XRAM1, and the
# IRAM with the bit-addressable RAM. Not the gaps between them: 0F000H-0F1FFH holds
# the ESFRs, and random bytes there switch XRAM1/XRAM2 off (XPERCON, 0F024H).
RAM = ((0xC000, 0xD800), (0xE000, 0xE800), (0xF200, 0xFE00))
RAM_SIZE = sum(hi - lo for lo, hi in RAM)
RAM_ADDR = [a for lo, hi in RAM for a in range(lo, hi)]     # offset in the RAM bytes -> address
RAM_OFF = [(lo, hi, sum(h - l for l, h in RAM[:i])) for i, (lo, hi) in enumerate(RAM)]
CAL_LO, CAL_HI = 0x90000, 0xA0000                  # the calibration page
FLASH_LO = 0x80000                                 # where the 512 KB image starts
STACKS = (0xF200, 0xF380)          # register bank 0F206H, system stack, user stack
CP, SP, USP = 0xF206, 0xF2C4, 0xF376
CALLEE_SAVED = ("R0", "R6", "R7", "R8", "R9")
REG = re.compile(r"R([LH]?)(\d+)")

# The harness around a call costs more than the simulation (a few percent of
# the suite): RAM in two reads, the registers and SFRs in one call each
# (openc166 0.7.67).


@dataclasses.dataclass
class Case:
    """One function to compare.

    func        name of the function in the reference image (PUBLIC label)
    new_func    its name in the new image, if different
    inputs      inputs(rng) -> {"R12": v, ..., 0xC24B: bytes or int (a word), ...,
                "cal": {0x90C31: bytes, ...}}; int keys are 16-bit data
                addresses (written through the DPPs) or linear ones (>= 10000H);
                ("linear", a) a linear address below 10000H (page 0)
    returns     registers compared after the call ("R4", "R5", "RL4", "PSW", "MDL", ...),
                and any other SFR by its name ("PW2"): RAM is compared, SFRs aren't;
                "USR0" compares PSW bit 6 alone (a _Bool result)
    preserves   registers that must be the same after the call as before it
    runs        random runs
    ram_mask    [(start, end)] RAM ranges left out of the comparison
    memory_mask {linear address: bits} of that memory left out of the comparison:
                state that depends on how long the call took (a CAN object's
                TXRQ, which the controller clears when its frame is sent)
    memory      [(start, end)] other memory compared after the call, by linear
                address (the CAN controllers' objects at 0EE00H/0EF00H)
    near        a near function (RET): it returns to an erased word in its own segment
    interrupt   an interrupt handler (RETI): called with an interrupt's frame (IP,
                CSP, PSW 0) on the system stack
    watch       calls to compare, in order: function names, or (name, ptr, len) to
                also compare the len bytes at ptr (register names: ("NAME", "R14",
                "R15"), or a data address and a count: ("NAME", 0xE7BC, 4), the
                bytes alone), or ("NAME", n): R12 and the next n-1 registers alone
                (what the callee takes); R12-R15 are recorded at each entry, but for ("NAME",)
                (a function that takes none). A ptr into the stacks
                (a word on the user stack) is recorded as
                "stack" and its bytes left out, but for ("NAME", "R12", "R15",
                "bytes"): the bytes compared, the pointer not; ("NAME", "R14",
                "R13", "bytes", 3) records R12 and the next 2 registers alone.
    stubs       far functions (by name, each image's own address) that return at
                once for the call: a RETS written at their entry. A callee that
                would run on the random RAM (a session's set-up) is still
                watched (its entry registers compared) without running.
    """
    func: str
    inputs: Callable[[random.Random], Dict] = lambda rng: {}
    new_func: Optional[str] = None
    returns: Tuple[str, ...] = ("R4",)
    preserves: Tuple[str, ...] = ()
    runs: int = 1000
    ram_mask: List[Tuple[int, int]] = dataclasses.field(default_factory=list)
    memory: List[Tuple[int, int]] = dataclasses.field(default_factory=list)
    memory_mask: Dict[int, int] = dataclasses.field(default_factory=dict)   # see above
    max_instructions: int = 200_000
    near: bool = False          # a near function (RET, called with CALLA/CALLR)
    interrupt: bool = False     # an interrupt handler (RETI)
    watch: Tuple = ()           # calls compared, see above
    stubs: Tuple = ()           # far functions that return at once (RETS), see above


class Image:
    # EXTP/EXTS/EXTR... and ATOMIC act on up to the next four instructions; a
    # boot snapshot taken inside such a sequence carries it into every call
    # (an EXTP #0 sent the calls' first stores to flash)
    EXT = ("EXTP", "EXTS", "EXTR", "EXTPR", "EXTSR", "ATOMIC")

    def _leave_ext_sequence(self):
        """step on until the last four instructions held no EXT*/ATOMIC"""
        recent = []
        for _ in range(1000):
            if len(recent) >= 4 and not any(m in self.EXT for m in recent[-4:]):
                return
            ins = sim.disassemble(self.s.read(self.s.pc, 4), self.s.pc)[0]
            recent.append(str(ins.text).split()[0].upper())
            self.s.step()
        raise RuntimeError("the boot stays in EXT sequences")

    def __init__(self, path, syms_path=None, base=None):
        """base: another Image whose boot snapshot this one starts from, with
        its own flash written over it (see the module docstring)"""
        self.path = path
        syms_path = syms_path or os.path.splitext(path)[0] + ".syms.json"
        if not os.path.exists(syms_path):
            raise SystemExit("%s: no symbol table (%s); rebuild with tools/build.py" % (path, syms_path))
        self.syms = {k.upper(): v for k, v in json.load(open(syms_path)).items()}
        self.s = sim.Simulator.from_file(path, board="5wy19")
        self.s.set_adc(1, 0x2A0)
        if base is not None:
            self.s.load(base.boot)
            with open(path, "rb") as f:
                self.s.write(FLASH_LO, f.read())
        else:
            self.s.run(BOOT_INSTRUCTIONS)
            self._leave_ext_sequence()
            # an SSC transfer the boot left under way ends at a fixed time into
            # every call, so its busy bit (SSCCON.12) after a call depends on
            # how long the call took: start with the SSC idle
            for _ in range(200):
                if not self.s.sfr["SSCCON"] & 0x1000:
                    break
                self.s.run(50)
                self._leave_ext_sequence()
            else:
                raise RuntimeError("the SSC stays busy after the boot")
        self.sentinel = self._find_sentinel()
        self.bp = self.s.break_at(self.sentinel)
        # for near functions (RET): an address in each code segment that the
        # calls don't execute: an erased word, else the segment's last word
        # (a breakpoint stops before it, whatever is there)
        self.near_sentinel = {}
        for seg in (0x8,) + tuple(range(0xA, 0x10)):      # the bootloader's and the application's
            a = self._find_erased(seg << 16, (seg + 1) << 16)
            if a is None:
                a = ((seg + 1) << 16) - 2
            self.near_sentinel[seg] = a
            self.s.break_at(a)
        # the call state every call starts from: PSW, the application's
        # DPPs and the register bank, in the snapshot
        self.s.sfr["PSW"] = 0
        for n, p in enumerate(ASW_DPP):
            self.s.sfr["DPP%d" % n] = p
        self.s.sfr["CP"] = CP
        # no interrupt runs during a call: calls start with IEN off, and some
        # set it (the application's scheduler, the flash writes' exit); a
        # request raised by then (a timer, an SSC transfer the boot left under
        # way) would come at a different point in each image, as their code
        # differs in length, and its handler would run on the random register
        # bank. So every source's enable is off in the snapshot.
        if base is None:
            for ic in self.ICS:
                self.s.sfr[ic] &= ~0x40                  # xxIE
        self.boot = self.s.save()
        self.cal = self.s.read(CAL_LO, CAL_HI - CAL_LO)
        # the flash between the first two RAM blocks, as it is after boot:
        # the two blocks go in one write with it in between
        self.gap = self.s.read(RAM[0][1], RAM[1][0] - RAM[0][1])

    # the interrupt control registers (C167CS)
    ICS = tuple("CC%dIC" % n for n in range(32)) + tuple("T%dIC" % n for n in range(9)) + (
        "ADCIC", "ADEIC", "CRIC", "PWMIC", "S0EIC", "S0RIC", "S0TBIC", "S0TIC",
        "SSCEIC", "SSCRIC", "SSCTIC", "XP0IC", "XP1IC", "XP2IC", "XP3IC")

    def _find_erased(self, lo, hi):
        """the last erased word (FFFFh) of lo..hi, below a run of them"""
        data = self.s.read(lo, hi - lo)
        i = data.rfind(b"\xff" * 8)
        return lo + (i & ~1) if i >= 0 else None

    def _find_sentinel(self):
        # a breakpoint address nothing executes: an erased word at the end of calibration
        for a in range(0x9F000, 0x9FF00, 2):
            if self.s.read(a, 2) == b"\xff\xff":
                return a
        raise RuntimeError("%s: no erased word for the return breakpoint" % self.path)

    def _data_address(self, a):
        # through the application's DPPs (set at every call), not the
        # simulator's current ones (a call may leave others)
        return ASW_DPP[a >> 14] << 14 | (a & 0x3FFF)

    def addr(self, name):
        n = name.upper()
        while n not in self.syms and n in RENAMED:
            n = RENAMED[n]
        try:
            return self.syms[n]
        except KeyError:
            raise SystemExit("%s: no PUBLIC label %s" % (self.path, name))

    def _watch(self, watch):
        """breakpoints that record each call in self.calls and never stop (one
        per function: several watches of one function record in their order)"""
        self.calls, ids, by_name = [], [], {}
        for w in watch:
            if isinstance(w, str):
                name, ptr, ln, args = w, None, None, True
            elif len(w) == 1:                   # ("NAME",): the call alone, no registers
                (name,), ptr, ln, args = w, None, None, False
            elif len(w) == 2:                   # ("NAME", n): its first n arguments, R12 on
                (name, args), ptr, ln = w, None, None
            else:
                (name, ptr, ln), args = w[:3], not isinstance(w[1], int)
            on_stack = len(w) >= 4 and w[3] == "bytes"
            if on_stack and len(w) == 5:        # and only R12 on, n of them
                args = w[4]

            def record(s, name=name, ptr=ptr, ln=ln, args=args, on_stack=on_stack):
                n = 4 if args is True else args or 0
                regs = tuple(s.r[i] for i in range(12, 12 + n))
                data = None
                if isinstance(ptr, int):          # a fixed data address and length
                    data = bytes(s.read(s.data_address(ptr), ln))
                elif ptr:
                    p = s.r[int(ptr[1:])]
                    if STACKS[0] <= p < STACKS[1]:
                        regs = tuple("stack" if s.r[i] == p else s.r[i] for i in range(12, 12 + n))
                        data = bytes(s.read(s.data_address(p), s.r[int(ln[1:])])) if on_stack else "stack"
                    else:
                        data = bytes(s.read(s.data_address(p), s.r[int(ln[1:])]))
                self.calls.append((name, regs, data))
                return False
            by_name.setdefault(name, []).append(record)
        for name, records in by_name.items():
            def run_all(s, records=records):
                for r in records:
                    r(s)
                return False
            ids.append(self.s.break_at(self.addr(name), run_all))
        return ids

    def prepare(self, ram, inputs):
        """a run's inputs, once for both images (their DPPs are the same):
        the RAM bytes with the inputs that fall in the compared RAM, the
        calibration patch as one span over the page after boot, the other
        writes in the inputs' order, and the registers"""
        ram = bytearray(ram)
        regs = [("R", 0, USP)]
        rest = []
        for k, v in inputs.items():
            if k == "cal":
                rest.extend(v.items())
            elif isinstance(k, str):
                k = k.upper()
                if k[0] == "R" and k[1:].isdigit():
                    regs.append(("R", int(k[1:]), v))
                else:
                    regs.append(("S", k, v))
            else:
                if isinstance(k, tuple):                # ("linear", a): below 10000H too
                    a = k[1]
                else:
                    a = self._data_address(k) if k < 0x10000 else k
                data = v if isinstance(v, (bytes, bytearray)) else (v & 0xFFFF).to_bytes(2, "little")
                n = len(data)
                for lo, hi, off in RAM_OFF:
                    if lo <= a and a + n <= hi:
                        ram[off + a - lo:off + a - lo + n] = data
                        break
                else:
                    rest.append((a, data))
        cal = [(a, data) for a, data in rest if CAL_LO <= a and a + len(data) <= CAL_HI]
        span = None
        if cal:
            lo = min(a for a, _ in cal)
            hi = max(a + len(data) for a, data in cal)
            buf = bytearray(self.cal[lo - CAL_LO:hi - CAL_LO])
            for a, data in cal:
                buf[a - lo:a - lo + len(data)] = data
            span = (lo, bytes(buf))
        other = [(a, data) for a, data in rest if not (CAL_LO <= a and a + len(data) <= CAL_HI)]
        return bytes(ram), span, other, regs

    def call(self, func, prep, max_instructions, near=False, watch=(), after=(), before=(), memory=(),
             stubs=()):
        """runs func on prepared inputs; the registers named in 'after' and
        'before' (R, RL, RH or SFR names) read after and before the call"""
        s = self.s
        s.load(self.boot)
        s.watchdog_frozen = True
        ram_in, span, other, regs = prep
        ram = bytearray(ram_in)
        # the return address on the system stack, in the RAM bytes: RET pops
        # IP and the near sentinel is in the function's segment; RETS pops IP
        # then CSP
        if near == "reti":
            # RETI pops IP, CSP, then PSW
            sentinel = self.sentinel
            sp = SP - 6
            ret = ((sentinel & 0xFFFF).to_bytes(2, "little") + (sentinel >> 16).to_bytes(2, "little")
                   + bytes(2))
        elif near:
            sentinel = self.near_sentinel[self.addr(func) >> 16]
            sp = SP - 2
            ret = (sentinel & 0xFFFF).to_bytes(2, "little")
        else:
            sentinel = self.sentinel
            sp = SP - 4
            ret = (sentinel & 0xFFFF).to_bytes(2, "little") + (sentinel >> 16).to_bytes(2, "little")
        lo2, hi2, off2 = RAM_OFF[2]
        ram[off2 + sp - lo2:off2 + sp - lo2 + len(ret)] = ret
        n0, n1 = RAM[0][1] - RAM[0][0], RAM[1][1] - RAM[1][0]
        s.write(RAM[0][0], ram[:n0] + self.gap + ram[n0:n0 + n1])
        s.write(RAM[2][0], ram[n0 + n1:])
        if span:
            s.write(*span)
        for a, data in other:
            s.write(a, data)
        for kind, k, v in regs:
            if kind == "R":
                s.r[k] = v
            else:
                s.sfr[k] = v
        s.sfr["SP"] = sp
        for lo, _ in RAM[:2]:
            if not s.describe(lo).startswith("XRAM"):
                raise RuntimeError("%04XH is %s, not XRAM (XPERCON %04X): the call would not "
                                   "see the RAM there" % (lo, s.describe(lo), s.sfr["XPERCON"]))
        b = self.regs(before) if before else {}
        s.pc = self.addr(func)
        start = s.instructions
        for name in stubs:
            s.write(self.addr(name), b"\xdb\x00")          # RETS
        ids = self._watch(watch)
        try:
            st = s.run(max_instructions)
        finally:
            for i in ids:
                s.delete(i)
        if s.pc != sentinel:
            raise RuntimeError("%s did not return within %d instructions (stopped at %s: %s)"
                               % (func, max_instructions, s.where(), st))
        low = s.read(RAM[0][0], RAM[1][1] - RAM[0][0])
        mem = low[:n0] + low[RAM[1][0] - RAM[0][0]:] + s.read(RAM[2][0], RAM[2][1] - RAM[2][0])
        self.memory = [bytes(s.read(lo, hi - lo)) for lo, hi in memory]
        return b, self.regs(after), mem, s.instructions - start

    def regs(self, names):
        """the named registers: Rn, RLn/RHn (its byte), else an SFR"""
        s = self.s
        r = s.r.all()
        out, sfrs = {}, []
        for n in names:
            m = REG.fullmatch(n)
            if m:
                v = r[int(m.group(2))]
                out[n] = v & 0xFF if m.group(1) == "L" else v >> 8 if m.group(1) == "H" else v
            else:
                sfrs.append(n)
        if sfrs:
            out.update(zip(sfrs, s.sfr.many(sfrs)))
        return out


# The freeze-frame list (5 bytes at 0C3DBH) indexes the DTC table at 5230H
# (page 28H, 0A1230H: 66h entries of 22 bytes); past its end, reads hit
# other data, including far pointers to code that moves between the images.
# Random RAM keeps the list below 60h (no random numbers drawn, so a test's
# other inputs stay the same); a test can still set it.
FF_LIST = [RAM_ADDR.index(a) for a in range(0xC3DB, 0xC3DB + 5)]


def random_ram(rng):
    ram = bytearray(rng.randbytes(RAM_SIZE))
    for off in FF_LIST:
        ram[off] %= 0x60
    return bytes(ram)


def compared_spans(masks):
    """the RAM-byte offset ranges outside the masked address ranges"""
    spans, start = [], None
    for off, a in enumerate(RAM_ADDR):
        free = not any(lo <= a < hi for lo, hi in masks)
        if free and start is None:
            start = off
        elif not free and start is not None:
            spans.append((start, off))
            start = None
    if start is not None:
        spans.append((start, len(RAM_ADDR)))
    return spans


def compare(case, ref, new, rng, verbose=False):
    failures, steps = [], [0, 0]
    masks = [STACKS] + list(case.ram_mask)
    spans = compared_spans(masks)
    # the registers compared: the results (USR0 is PSW bit 6) after the call,
    # the saved ones before and after (the new image's)
    saved = tuple(dict.fromkeys(CALLEE_SAVED + tuple(case.preserves)))
    after = tuple(dict.fromkeys(tuple("PSW" if r == "USR0" else r for r in case.returns) + saved))
    for run in range(case.runs):
        ram = random_ram(rng)
        inputs = case.inputs(rng)
        # the register bank lives in the compared RAM: R1..R15 start random unless given
        prep = ref.prepare(ram, inputs)
        kind = "reti" if case.interrupt else case.near
        _, a0, m0, n0 = ref.call(case.func, prep, case.max_instructions, kind, case.watch, after,
                                 memory=case.memory, stubs=case.stubs)
        b1, a1, m1, n1 = new.call(case.new_func or case.func, prep, case.max_instructions, kind,
                                  case.watch, after, saved, memory=case.memory, stubs=case.stubs)
        steps[0] += n0
        steps[1] += n1
        diffs = []
        for a in (a0, a1):
            if "USR0" in case.returns:
                a["USR0"] = a["PSW"] >> 6 & 1
        for r in case.returns:
            if a0[r] != a1[r]:
                diffs.append("%s: ref %04X new %04X" % (r, a0[r], a1[r]))
        for r in CALLEE_SAVED + tuple(case.preserves):
            if a1[r] != b1[r]:
                diffs.append("%s not preserved: %04X -> %04X" % (r, b1[r], a1[r]))
        if case.watch and ref.calls != new.calls:
            for i, (c0, c1) in enumerate(zip(ref.calls, new.calls)):
                if c0 != c1:
                    diffs.append("call %d: ref %s new %s" % (i, c0, c1))
                    break
            if len(ref.calls) != len(new.calls):
                diffs.append("calls: ref %d new %d" % (len(ref.calls), len(new.calls)))
        for s0, s1 in spans:
            if m0[s0:s1] != m1[s0:s1]:
                for off in range(s0, s1):
                    if m0[off] != m1[off]:
                        diffs.append("RAM %04X: ref %02X new %02X" % (RAM_ADDR[off], m0[off], m1[off]))
        for (lo, _), x0, x1 in zip(case.memory, ref.memory, new.memory):
            for off in range(len(x0)):
                keep = ~case.memory_mask.get(lo + off, 0) & 0xFF
                if x0[off] & keep != x1[off] & keep:
                    diffs.append("MEM %05X: ref %02X new %02X" % (lo + off, x0[off], x1[off]))
        if diffs:
            failures.append((run, inputs, diffs))
            if len(failures) >= 5:
                break
    return failures, steps


REF_TOOLS = ("build.py", "layout.py", "cc.py", "gen_c_headers.py")   # copied into each reference
_stamp = []


def ref_stamp():
    """What a reference image depends on besides its commit: this checkout's REF_TOOLS,
    the openc166 version and the C166 clang. A reference with another stamp is rebuilt
    (CI restores the images from a cache: .github/workflows/build.yml)."""
    if not _stamp:
        import cc
        import openc166
        h = hashlib.sha256()
        for f in REF_TOOLS:
            p = os.path.join(HERE, f)
            h.update(f.encode() + b"\0" + (open(p, "rb").read() if os.path.exists(p) else b"") + b"\0")
        h.update(("openc166 %s\0" % openc166.__version__).encode())
        c = cc.clang()
        if c:
            h.update(subprocess.run([c, "--version"], capture_output=True).stdout)
        _stamp.append(h.hexdigest())
    return _stamp[0]


def build_ref(ref):
    """the image for a reference: a path, or a commit built into build/ref/<commit>."""
    if os.path.exists(ref):
        return ref
    commit = subprocess.run(["git", "rev-parse", "--short=12", ref], cwd=REPO,
                            capture_output=True, text=True, check=True).stdout.strip()
    out = os.path.join(REPO, "build", "ref", commit)
    img = os.path.join(out, "build", "out", "opengk01.bin")
    stamp = os.path.join(out, "build", "out", "ref.stamp")
    if os.path.exists(img) and os.path.exists(os.path.splitext(img)[0] + ".syms.json"):
        # an image built before the stamps existed has none: it is kept, as before
        if not os.path.exists(stamp) or open(stamp).read().strip() == ref_stamp():
            return img
        print("ref   %s was built with other tools: rebuilding" % commit, flush=True)
        shutil.rmtree(out)
    print("ref   building %s into %s" % (commit, os.path.relpath(out, REPO)), flush=True)
    tar = subprocess.run(["git", "archive", commit], cwd=REPO, capture_output=True, check=True).stdout
    os.makedirs(out, exist_ok=True)
    tarfile.open(fileobj=io.BytesIO(tar)).extractall(out, filter="data")
    # the reference's own build script, with this checkout's tools for the symbol table
    # (old commits don't write one): tools/build.py from here, firmware/ from there
    tools = os.path.join(out, "tools")
    for f in REF_TOOLS:
        if os.path.exists(os.path.join(HERE, f)):
            open(os.path.join(tools, f), "wb").write(open(os.path.join(HERE, f), "rb").read())
    # the reference's tree has no build/tools: give it this checkout's C166 clang
    import cc
    env = dict(os.environ)
    if cc.clang():
        env["C166_CLANG"] = cc.clang()
    r = subprocess.run([sys.executable, os.path.join(tools, "build.py"), "--no-a2l"], cwd=out,
                       capture_output=True, text=True, env=env)
    if r.returncode != 0:
        raise SystemExit("reference build of %s failed:\n%s%s" % (commit, r.stdout[-2000:], r.stderr[-2000:]))
    with open(stamp, "w") as f:
        f.write(ref_stamp() + "\n")
    return img


def load_tests(path):
    spec = importlib.util.spec_from_file_location(os.path.basename(path)[:-3], path)
    m = importlib.util.module_from_spec(spec)
    sys.path.insert(0, HERE)
    spec.loader.exec_module(m)
    return m


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="*")
    ap.add_argument("--new", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
    ap.add_argument("--runs", type=int, default=None, help="random runs per case (default: the case's)")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--jobs", "-j", type=int, default=1,
                    help="test files run at once, each in its own process (default 1)")
    a = ap.parse_args()
    files = a.files or sorted(glob.glob(os.path.join(REPO, "tests", "diff", "test_*.py")))
    # the references are built here, before any test runs (each once, --jobs
    # at a time: a build is a subprocess)
    weight, refs = {}, set()
    for f in files:
        m = load_tests(f)
        refs.add(m.REF)
        weight[f] = sum(a.runs or c.runs for c in m.TESTS)
    import concurrent.futures
    with concurrent.futures.ThreadPoolExecutor(max(a.jobs, 1)) as pool:
        list(pool.map(build_ref, sorted(refs)))
    bad = 0
    if a.jobs <= 1:
        for f in files:
            out, n = run_file(f, a.new, a.runs, a.seed)
            print(out, end="", flush=True)
            bad += n
    else:
        # the files with the most runs first, so no long one starts last
        import multiprocessing
        order = sorted(files, key=lambda f: -weight[f])
        with concurrent.futures.ProcessPoolExecutor(
                a.jobs, mp_context=multiprocessing.get_context("spawn")) as pool:
            futures = [pool.submit(run_file, f, a.new, a.runs, a.seed) for f in order]
            for fut in concurrent.futures.as_completed(futures):
                out, n = fut.result()
                print(out, end="", flush=True)
                bad += n
    sys.exit(1 if bad else 0)


_images = {}        # per process: path -> Image


def _image(path, base=None):
    key = (path, base.path if base else None)
    if key not in _images:
        _images[key] = Image(path, base=base)
    return _images[key]


def run_file(f, new_path, runs, seed):
    """Runs one test file's cases; returns its report and how many failed."""
    m = load_tests(f)
    new = _image(new_path)
    ref = _image(build_ref(m.REF), base=new)
    out, bad = [], 0
    for case in m.TESTS:
        if runs:
            case = dataclasses.replace(case, runs=runs)
        rng = random.Random("%d/%s/%s" % (seed, os.path.basename(f), case.func))
        fails, steps = compare(case, ref, new, rng)
        name = "%s: %s" % (os.path.relpath(f, REPO), case.func)
        if fails:
            bad += 1
            out.append("FAIL  %s" % name)
            for run, inputs, diffs in fails:
                shown = {("%04X" % k if isinstance(k, int) else k):
                         ("%04X" % v if isinstance(v, int) else v.hex() if isinstance(v, (bytes, bytearray)) else v)
                         for k, v in inputs.items()}
                out.append("      run %d, inputs %s" % (run, shown))
                out.extend("        " + d for d in diffs[:8])
        else:
            out.append("ok    %-50s %5d runs   instructions ref %d  new %d (%+.0f%%)" % (
                name, case.runs, steps[0], steps[1],
                100.0 * (steps[1] - steps[0]) / steps[0] if steps[0] else 0))
    return "".join(line + "\n" for line in out), bad


if __name__ == "__main__":
    main()
