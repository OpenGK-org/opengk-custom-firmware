#!/usr/bin/env python3
"""KWP2000 on CAN (ISO 15765) against the application, in openc166's simulator.

kwp_session.py checks the K-line; this checks the CAN transport
(bsw/boot_commobj.c) and the services behind it, end to end. The image boots
on the simulated 5WY19 board and a tester on CAN2 (500 kbit/s; requests on
7E0H physical and 7DFH functional, responses on 7E8H) runs these checks:

  frames      single frames, a multi-frame response (the tester's flow control
              with no limit, then a block size of 2 and STmin 10 ms, which the
              ECU must keep), a multi-frame request (the ECU's flow control
              must be 30 08 02), the 8-byte frames padded with 00H
  timeouts    the tester's flow control 70 ms after the first frame is taken,
              at 85 ms the response is dropped (N_Bs); a consecutive frame
              145 ms after the ECU's flow control is taken, at 160 ms the
              request is lost (N_Cr); a consecutive frame out of sequence
              drops the request
  functional  7DFH: an OBD request is answered on 7E8H, TesterPresent 3E 80
              gets no answer, a first frame gets no flow control
  session     10 90 (the GDS tester's session), an output test on and off
              (30 1A 07 FF / 00), then no TesterPresent for 6 s: the session
              ends and 30h is refused again

Each check has its expected result (docs/firmware/kwp-transports.md,
kwp-dispatcher.md); with --ref the transcripts of two images must also be
the same, byte for byte.

Usage:
  tools/kwp_can.py                       build/out/opengk01.bin
  tools/kwp_can.py --ref IMG [--new IMG] also compare two images
  tools/kwp_can.py --show                print the transcript
"""
import argparse
import os
import sys

from openc166 import sim

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
PHYS, FUNC, RESP = 0x7E0, 0x7DF, 0x7E8
STEP = 0.0005                   # the tester's polling step (s)


class Tester:
    def __init__(self, image):
        self.s = sim.Simulator(bytes(image), board="5wy19")
        self.s.set_adc(1, 0x2A0)        # battery voltage
        self.s.run_for(1.5)
        self.s.can_receive(2)
        self.q = []                     # frames received but not yet taken

    def poll(self):
        self.s.run_for(STEP)
        self.q += [(self.s.time, bytes(f.data)) for f in self.s.can_receive(2) if f.id == RESP]

    def send(self, can_id, data):
        self.s.can_send(can_id, bytes(data) + bytes(8 - len(data)), controller=2)

    def frames(self, seconds):
        """the ECU's frames on 7E8H within 'seconds', as (ms, data)"""
        t0 = self.s.time
        while self.s.time - t0 < seconds:
            self.poll()
        out = [(round((t - t0) * 1000, 1), d) for t, d in self.q]
        self.q = []
        return out

    def first(self, seconds):
        """the ECU's next frame on 7E8H within 'seconds' (ms, data), or None"""
        t0 = self.s.time
        while not self.q and self.s.time - t0 < seconds:
            self.poll()
        if not self.q:
            return None
        t, d = self.q.pop(0)
        return round((t - t0) * 1000, 1), d

    def request(self, pdu, can_id=PHYS, bs=0, st=0, timeout=0.5, log=None):
        """a request; the response's data bytes (b'' when none came). A
        multi-frame response gets the flow control bs/st; the frames' times
        go to 'log' (list of (ms, frame)). Response pending (7F xx 78) is
        waited out."""
        if len(pdu) <= 7:
            self.send(can_id, bytes([len(pdu)]) + pdu)
        else:
            self.send(can_id, bytes([0x10 | len(pdu) >> 8, len(pdu) & 0xFF]) + pdu[:6])
            fc = self.first(0.1)
            if not fc or fc[1][0] >> 4 != 3:
                return b"<no flow control>"
            if log is not None:
                log.append((self.s.time * 1000 - 0, fc[1]))
            pos, sn = 6, 1
            while pos < len(pdu):
                self.send(can_id, bytes([0x20 | sn]) + pdu[pos:pos + 7])
                pos, sn = pos + 7, (sn + 1) & 0x0F
                if fc[1][2]:
                    self.s.run_for(fc[1][2] / 1000)
        while True:
            f = self.first(timeout)
            if f is None:
                return b""
            if log is not None:
                log.append((self.s.time * 1000, f[1]))
            d = f[1]
            if d[0] >> 4 == 0:
                r = d[1:1 + (d[0] & 0x0F)]
                if len(r) >= 3 and r[0] == 0x7F and r[2] == 0x78:
                    continue
                return r
            if d[0] >> 4 != 1:
                return b"<unexpected %s>" % d.hex().encode()
            n = (d[0] & 0x0F) << 8 | d[1]
            r = d[2:]
            self.send(can_id if can_id == PHYS else PHYS, b"\x30" + bytes([bs, st]))
            sn, k = 1, 0
            while len(r) < n:
                f = self.first(0.2)
                if f is None:
                    return b"<lost after %d of %d>" % (len(r), n)
                if log is not None:
                    log.append((self.s.time * 1000, f[1]))
                if f[1][0] != 0x20 | sn:
                    return b"<sequence %s>" % f[1].hex().encode()
                r += f[1][1:]
                sn, k = (sn + 1) & 0x0F, k + 1
                if bs and k == bs and len(r) < n:
                    k = 0
                    self.send(PHYS, b"\x30" + bytes([bs, st]))
            return r[:n]


def text(r):
    """a result for the transcript: bytes in hex, a note as text"""
    if r and all(32 <= c < 127 for c in r) and (b" " in r or r[:1] == b"<"):
        return r.decode()
    return r.hex(" ")[:47] or "(none)"


def check(out, name, got, ok):
    out.append((name, got, ok))


def frames_checks(img):
    out = []
    t = Tester(img)
    check(out, "3E 00 (single frames)", r := t.request(b"\x3e\x00"), r[:1] == b"\x7e")
    log = []
    r = t.request(b"\x1a\x80", log=log)
    check(out, "1A 80 (multi-frame, no limit)", r, r[:2] == b"\x5a\x80" and len(r) > 7)
    check(out, "  frames padded to 8 bytes", b"%d frames" % len(log), all(len(d) == 8 for _, d in log))
    log = []
    r2 = t.request(b"\x1a\x80", bs=2, st=10, log=log)
    check(out, "1A 80 (block size 2, STmin 10 ms)", r2, r2 == r)
    cfs = [ms for ms, d in log if d[0] >> 4 == 2]
    gaps = [cfs[i + 1] - cfs[i] for i in range(0, len(cfs) - 1, 2)]     # within each block of 2
    check(out, "  consecutive frames >= STmin apart", (b"all >= 10 ms" if min(gaps) >= 9.5 else b"min gap %.1f ms" % min(gaps)) if gaps else b"no gaps",
          bool(gaps) and min(gaps) >= 9.5)
    log = []
    r = t.request(b"\x1a\x80" + b"\x00" * 8, log=log)
    fc = [d for _, d in log if d[0] >> 4 == 3]
    check(out, "multi-frame request: the ECU's flow control", fc[0][:3] if fc else b"no flow control",
          bool(fc) and fc[0][:3] == b"\x30\x08\x02")
    check(out, "  and its answer", r, r[:1] in (b"\x5a", b"\x7f"))
    return out


def timeout_checks(img):
    out = []
    for delay, want in ((0.070, True), (0.085, False)):
        t = Tester(img)
        t.send(PHYS, b"\x02\x1a\x80")
        ff = t.first(0.1)
        t.s.run_for(delay)
        t.send(PHYS, b"\x30\x00\x00")
        n = sum(1 for _, d in t.frames(0.1) if d[0] >> 4 == 2)
        check(out, "N_Bs: flow control after %d ms" % (delay * 1000),
              b"%d consecutive frames" % n, (n > 0) == want)
    for delay, want in ((0.145, True), (0.160, False)):
        t = Tester(img)
        t.send(PHYS, b"\x10\x0a\x1a\x80\x00\x00\x00\x00")
        t.first(0.1)                                  # the ECU's flow control
        t.s.run_for(delay)
        t.send(PHYS, b"\x21\x00\x00\x00\x00\x00\x00\x00")
        f = t.first(0.2)
        check(out, "N_Cr: consecutive frame after %d ms" % (delay * 1000),
              f[1] if f else b"no answer", (f is not None) == want)
    t = Tester(img)
    t.send(PHYS, b"\x10\x0a\x1a\x80\x00\x00\x00\x00")
    t.first(0.1)
    t.send(PHYS, b"\x22\x00\x00\x00\x00\x00\x00\x00")
    f = t.first(0.2)
    check(out, "consecutive frame out of sequence", f[1] if f else b"no answer", f is None)
    return out


def functional_checks(img):
    out = []
    t = Tester(img)
    check(out, "7DF 01 00 (OBD PIDs)", r := t.request(b"\x01\x00", can_id=FUNC), r[:2] == b"\x41\x00")
    check(out, "7DF 3E 80 (no answer)", r := t.request(b"\x3e\x80", can_id=FUNC, timeout=0.2), r == b"")
    t.send(FUNC, b"\x10\x0a\x1a\x80\x00\x00\x00\x00")
    f = t.first(0.2)
    check(out, "7DF first frame (no flow control)", f[1] if f else b"no frame", f is None)
    return out


def session_checks(img):
    out = []
    t = Tester(img)
    check(out, "30 1A 07 FF in session 81", r := t.request(b"\x30\x1a\x07\xff"), r == b"\x7f\x30\x80")
    check(out, "10 90", r := t.request(b"\x10\x90"), r[:1] == b"\x50")
    on = t.request(b"\x30\x1a\x07\xff")
    check(out, "30 1A 07 FF (fan relay high on)", on, on[:2] == b"\x70\x1a" or on[:1] == b"\x7f")
    check(out, "30 1A 07 00 (off)", r := t.request(b"\x30\x1a\x07\x00"), r[:1] == on[:1])
    t.s.run_for(6.0)                                   # no TesterPresent: P3 (5 s) ends 90h
    check(out, "30 1A 07 FF after 6 s without 3E", r := t.request(b"\x30\x1a\x07\xff"), r == b"\x7f\x30\x80")
    return out


CHECKS = (("frames", frames_checks), ("timeouts", timeout_checks),
          ("functional", functional_checks), ("session", session_checks))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--ref", default=None, help="compare with this image too")
    ap.add_argument("--new", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
    ap.add_argument("--show", action="store_true")
    a = ap.parse_args()
    new = open(a.new, "rb").read()
    ref = open(a.ref, "rb").read() if a.ref and os.path.abspath(a.ref) != os.path.abspath(a.new) else None
    bad = 0
    for group, fn in CHECKS:
        got = fn(new)
        want = fn(ref) if ref else got
        nbad = 0
        for (name, r, ok), (_, r2, _) in zip(got, want):
            same = r == r2
            nbad += (not ok) + (not same)
            if a.show or not ok or not same:
                print("%-4s %-46s %s%s" % ("ok" if ok and same else "FAIL" if not ok else "DIFF",
                                          name, text(r),
                                          "" if same else "\n%51s %s" % ("ref:", text(r2))))
        print("%s %s: %d checks" % ("ok  " if not nbad else "FAIL", group, len(got)))
        bad += nbad
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
