#!/usr/bin/env python3
"""A scripted KWP2000 session on the K-line, in openc166's simulator, compared
between two firmware images.

The bootloader's KWP services (session, identification, security access,
memory reads, the programming requests) are what a bootloader rewrite must
keep; difftest checks single functions, this checks them talking to a tester.
Each image boots on the simulated 5WY19 board and a tester (fast init at
10400 baud, K-line echo, P3 = 60 ms) sends the same requests; every response
must be the same, byte for byte.

Two scenarios:
  boot   the application signature (09FFF0H) erased: cstart finds no valid
         application and the bootloader's own download loop answers
  app    the image as built: the application answers, through the
         bootloader's KWP layer (its service tables are in page 0)

  flash  the program area 00H (no application: cstart stays in the bootloader),
         then GKFlasher's programming: erase (31 00), download and transfer the
         program from 0A0010H, erase the calibration (31 01) and download it,
         verify (31 02); the flash must then hold the image from 090000H,
         after a power-on reset the application must answer. Needs openc166
         0.7.76 (flash behind CS1, docs/compiler-issues.md 49). At 10400 baud
         about 10 minutes of simulated time, 3 of real. As GKFlasher does,
         83 00 and 83 03 after the session raise P3max to about 63 s: the
         verify's background checks take about 15 s, and at the default 5 s
         the session would end before 31 02 answers.

Usage:
  tools/kwp_session.py                       build/out/opengk01.bin against itself
  tools/kwp_session.py --ref IMG [--new IMG] compare two images
  tools/kwp_session.py --show                print the transcript
"""
import argparse
import os
import sys

from openc166 import sim

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FLASH_BASE = 0x80000            # the 512 KB image starts at 080000H
SIGNATURE = 0x9FFF0             # BL_check_app_signature_09fff0
ECU, TESTER = 0x11, 0xF1


def key(seed):
    """GKFlasher's key for security access level 1 (flasher/ecu.py)."""
    k = 0x9360
    for _ in range(0x24):
        k = (k * 2) ^ seed
    return k & 0xFFFF


class Tester:
    def __init__(self, image):
        self.s = sim.Simulator(bytes(image), board="5wy19")
        self.s.serial_echo = True       # one wire: the tester hears itself
        self.s.set_adc(1, 0x2A0)        # battery voltage

    def frame(self, pdu):
        f = bytes([0x80 + len(pdu), ECU, TESTER]) + pdu if len(pdu) < 64 else \
            bytes([0x80, ECU, TESTER, len(pdu)]) + pdu
        return f + bytes([sum(f) & 0xFF])

    def connect(self):
        """fast init (25 ms low, 25 ms high) and StartCommunication."""
        self.s.run_for(0.025)
        self.s.serial_break(0.025)
        self.s.run_for(0.025)
        return self.request(b"\x81", p3=0)

    def request(self, pdu, p3=0.06, timeout=30.0):
        """the response's data bytes (service id first); b'' when none came.
        'Response pending' (7F xx 78) is waited out."""
        s = self.s
        if p3:
            s.run_for(p3)
        s.serial_receive()
        f = self.frame(pdu)
        s.serial_send(f)
        buf, waited = b"", 0.0
        while waited < timeout:
            s.run_for(0.02)
            waited += 0.02
            buf += s.serial_receive(baud=10400)
            if buf[:len(f)] == f:           # our own echo
                buf = buf[len(f):]
            if not buf:
                continue
            h = 3 if buf[0] & 0x3F else 4
            if len(buf) < h:
                continue
            n = buf[0] & 0x3F or buf[3]
            if len(buf) < h + n + 1:
                continue
            if sum(buf[:h + n]) & 0xFF != buf[h + n]:
                return b"<checksum>" + buf
            d = buf[h:h + n]
            if len(d) >= 3 and d[0] == 0x7F and d[2] == 0x78:
                buf = buf[h + n + 1:]
                continue
            return d
        return b""

    def unlock(self):
        """security access level 1; held off for about 10 s after power-on."""
        for _ in range(60):
            seed = self.request(b"\x27\x01")
            if seed[:2] != b"\x7f\x27":
                break
            self.s.run_for(0.5)
        out = [(b"\x27\x01", seed)]
        if seed[:2] == b"\x67\x01" and sum(seed[2:]):
            k = key(int.from_bytes(seed[2:], "big")).to_bytes(2, "big")
            out.append((b"\x27\x02" + k, self.request(b"\x27\x02" + k)))
        return out

    def unlock_siemens(self, image):
        """security access level 0FDH: the key is stored in flash at 3F60H.
        At that level ReadMemoryByAddress may read the flash."""
        k = bytes(image[0x3F60:0x3F64])
        return [(b"\x27\xfd", self.request(b"\x27\xfd")),
                (b"\x27\xfe" + k, self.request(b"\x27\xfe" + k))]


# requests after the programming session and security access; the ECU's
# answers (or refusals) are compared, whatever they are.  Reads of code (the
# bootloader at 088000H, the application from 0A0000H) answer with whatever the
# image holds there, which a rewrite changes: for those only the response's
# service id and length are compared (CODE_READS).
COMMON = [
    b"\x1a\x80", b"\x1a\x87", b"\x1a\x8c", b"\x1a\x8f", b"\x1a\x99",   # identification
    b"\x3e\x01", b"\x3e",                                              # tester present
    b"\x23\x09\x00\x40\x08",                                           # calibration id
    b"\x23\x08\x80\x00\x10",                                           # bootloader code
    b"\x23\x00\x3e\x00\x10",                                           # boot info
    b"\x23\x0a\x00\x00\x40",                                           # application
    b"\x23\x0a\x00\x00\x08\x00LZ",                                     # LZSS read (custom)
    b"\x23\x09\x00\x00\x01\x00LZ",
    b"\x23\xff\xff\xf0\x10",                                           # outside the flash
    b"\x31\x03",                                                       # reprogramming status
    b"\x31\x7f",                                                       # unknown routine
    b"\x34\x0a\x00\x10\x00\x00\x01\x00",                               # download before erase
    b"\x36" + bytes(16),                                               # transfer without download
    b"\x37",
    b"\x99",                                                           # unknown service
    b"\x10",                                                           # short request
    b"\x83\x00",                                                       # timing parameters
    b"\x20",                                                           # stop session
]


def code_read(pdu):
    """a ReadMemoryByAddress of code (segment 8 or 0AH and up)"""
    return pdu[:1] == b"\x23" and len(pdu) >= 4 and (pdu[1] == 0x08 or 0x0A <= pdu[1] <= 0x0F)


def same(pdu, r1, r2):
    if code_read(pdu) and r1[:1] == b"\x63":
        return r2[:1] == b"\x63" and len(r1) == len(r2)
    return r1 == r2


def trim(payload):
    """GKFlasher's dynamic_find_end: the erased tail off, to a multiple of 254"""
    end = len(payload.rstrip(b"\xff"))
    return payload[:min(len(payload), -(-end // 254) * 254)]


def download(t, address, payload):
    """RequestDownload, TransferData in 254-byte blocks, RequestTransferExit"""
    out = [(b"\x34", t.request(b"\x34" + address.to_bytes(3, "big") + b"\x00" +
                                len(payload).to_bytes(3, "big")))]
    for o in range(0, len(payload), 254):
        r = t.request(b"\x36" + payload[o:o + 254])
        if r[:1] != b"\x76":
            out.append((b"\x36", r))
            return out
    out.append((b"\x36", b"\x76 x%d" % (-(-len(payload) // 254))))
    out.append((b"\x37", t.request(b"\x37")))
    return out


def flash(image_path):
    """GKFlasher's programming of the program and calibration areas into an ECU
    whose program area holds no application (00H: cstart stays in the
    bootloader), then a power-on reset: the transcript, and whether the flash
    then holds the image and the application answers."""
    img = open(image_path, "rb").read()
    blank = bytearray(img)
    blank[0x20000:0x80000] = b"\x00" * 0x60000
    t = Tester(blank)
    t.s.run_for(0.5)
    out = [(b"\x81", t.connect())]
    out.append((b"\x10\x85", t.request(b"\x10\x85")))
    # GKFlasher's negotiate_timing: the limits, then those limits set; this
    # raises P3max to about 63 s, which the verify's background checks need
    limits = t.request(b"\x83\x00")
    out.append((b"\x83\x00", limits))
    if limits[:2] == b"\xc3\x00":
        out.append((b"\x83\x03", t.request(b"\x83\x03" + limits[2:])))
    out += t.unlock()
    out.append((b"\x31\x00", t.request(b"\x31\x00", timeout=60.0)))          # erase 0A0000H-0FFFFFH
    out += download(t, 0xA0010, trim(img[0x20010:0x80000]))
    out.append((b"\x31\x01", t.request(b"\x31\x01", timeout=60.0)))          # erase the calibration
    out += download(t, 0x890000, trim(img[0x10000:0x20000 - 16]))              # GKFlasher's +800000H
    # verify and mark valid: the background checks run first (about 15 s)
    out.append((b"\x31\x02", t.request(b"\x31\x02", timeout=120.0)))
    got = t.s.read(FLASH_BASE, 0x80000)
    marks = ((0x1FFF0, 0x20000), (0x20000, 0x20010))   # the signature and header 31 02 writes
    diff = [i for i in range(0x10000, 0x80000) if got[i] != img[i]
            and not any(lo <= i < hi for lo, hi in marks)]
    out.append((b"flash", ("holds the image" if not diff else
                           "%d bytes differ, first at %05XH" % (len(diff), FLASH_BASE + diff[0])).encode()))
    out.append((b"marks", b"written" if all(got[lo:hi] == img[lo:hi] for lo, hi in marks) else b"not written"))
    t.s.reset()
    t.s.set_adc(1, 0x2A0)
    t.s.run_for(5.0)
    # the application spends most of this second in the bootloader's CRC step
    # (its background checks, through page 0): sample where the CPU is, at an
    # interval that isn't a multiple of the scheduler's 10 ms tick (every
    # 10 ms sample saw the same phase of it, so the count, about 20-30 of 100,
    # moved with the layout); the bootloader's download loop never gets there
    app = 0
    for _ in range(1000):
        t.s.run_for(0.000997)
        app += t.s.pc >= 0xA0000
    out.append((b"reset", b"application" if app > 50 else b"bootloader"))
    out.append((b"\x81", t.connect()))
    return out


def run(image_path, scenario):
    if scenario == "flash":
        return flash(image_path)
    img = bytearray(open(image_path, "rb").read())
    if scenario == "boot":
        off = SIGNATURE - FLASH_BASE
        img[off:off + 4] = b"\xff" * 4
    t = Tester(img)
    t.s.run_for(6.0 if scenario == "app" else 0.5)     # the application waits for the boot CRC
    out = [(b"\x81", t.connect())]
    out.append((b"\x10\x85", t.request(b"\x10\x85")))
    out += t.unlock()
    out += t.unlock_siemens(img)
    for pdu in COMMON[:-1]:
        out.append((pdu, t.request(pdu, timeout=5.0)))
    # last, in the session (COMMON's last, 20 StopDiagnosticSession, ends it), ECUReset: armed by the answer, the next pass resets the CPU (SRST);
    # cstart's RAM set-up then clears a marker left in XRAM
    out += t.unlock()       # the refusals above dropped it
    t.s.write(0xD7F0, b"\xa5\x5a")
    out.append((b"\x11\x01", t.request(b"\x11\x01")))
    t.s.run_for(0.5)
    out.append((b"reset", b"yes" if t.s.read(0xD7F0, 2) != b"\xa5\x5a" else b"no"))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--ref", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
    ap.add_argument("--new", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
    ap.add_argument("--scenario", choices=("boot", "app", "flash", "all"), default="all")
    ap.add_argument("--show", action="store_true")
    a = ap.parse_args()
    bad = 0
    for sc in (("boot", "app", "flash") if a.scenario == "all" else (a.scenario,)):
        bad0 = bad
        ref = run(a.ref, sc)
        new = ref if os.path.abspath(a.new) == os.path.abspath(a.ref) else run(a.new, sc)
        answered = sum(1 for _, r in ref if r)
        for (pdu, r1), (_, r2) in zip(ref, new):
            ok = same(pdu, r1, r2)
            bad += not ok
            if a.show or not ok:
                print("%-4s %-5s %-24s %s%s" % ("ok" if ok else "DIFF", sc, pdu.hex()[:24],
                                                r1.hex()[:48], "" if ok else "\n%35s %s" % ("new:", r2.hex()[:48])))
        print("%s %s: %d requests, %d answered" % ("ok  " if bad == bad0 else "FAIL", sc, len(ref), answered))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
