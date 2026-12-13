#!/usr/bin/env python3
"""The A2L's CCP DAQ lists and checksum against the firmware, in openc166's simulator.

The image boots on the simulated 5WY19 board and a CCP master on CAN2
(CRO 6A0H, DTO 6A1H) connects and unlocks DAQ. For every DAQ list the A2L
declares (SOURCE / QP_BLOB), GET_DAQ_SIZE must answer its LENGTH and
FIRST_PID. The lists on a time raster (cse 4, 10 ms) are then started with
two ODTs (n_eng and a byte) and must send on their CAN_ID_FIXED at their
rate: the whole list each event (list 30) or, for one declared "one ODT
each", one ODT an event in turn (list 31). The segment lists (1-4) need a
turning engine and are only sized here. Then BUILD_CHKSUM over blocks of the
calibration must answer the CRC-16 (polynomial 1021H, start FFFFH) of the
image's bytes, for blocks up to the A2L's CHECKSUM_PARAM maximum, and refuse a
longer one (32H).

Usage: tools/ccp_daq.py [--image build/out/opengk01.bin] [--a2l build/out/opengk01.a2l]
"""
import argparse
import os
import re
import sys

from openc166 import sim

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CRO, DTO = 0x6A0, 0x6A1
N_ENG = 0xC93C                  # a word the firmware recomputes only with the engine turning


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def daq_lists(a2l):
    """(list, name, length, can_id, raster, first_pid, cse, rate) per SOURCE block."""
    out = []
    for m in re.finditer(r"/begin SOURCE\s+\"([^\"]*)\"\s+(\d+)\s+(\d+)\s+/begin QP_BLOB\s+(\d+)(.*?)/end QP_BLOB",
                         a2l, re.S):
        body = m.group(5)

        def num(key):
            return int(re.search(key + r"\s+(\w+)", body).group(1), 0)
        out.append(dict(name=m.group(1), cse=int(m.group(2)), rate=int(m.group(3)), list=int(m.group(4)),
                        length=num("LENGTH"), can_id=num("CAN_ID_FIXED"), raster=num("RASTER"),
                        first_pid=num("FIRST_PID")))
    return out


class Master:
    def __init__(self, image):
        self.s = sim.Simulator(image, board="5wy19")
        self.s.set_adc(1, 0x2A0)        # battery voltage
        self.s.run_for(0.5)
        self.ctr = 0

    def cro(self, *b, err=False):
        """one command's CRM (from 6A1H); with err, also when it reports an error."""
        self.ctr = (self.ctr + 1) & 0xFF
        d = bytes([b[0], self.ctr] + list(b[1:]))
        self.s.can_send(CRO, d + bytes(8 - len(d)), controller=2)
        self.s.run_for(0.03)
        frames = self.s.can_receive(2)
        crm = [f for f in frames if f.id == DTO and f.data[0] == 0xFF and f.data[2] == self.ctr]
        if not crm:
            raise SystemExit("no response to CRO %02XH" % b[0])
        if crm[0].data[1] != 0 and not err:
            raise SystemExit("CRO %02XH: error %02XH" % (b[0], crm[0].data[1]))
        return bytes(crm[0].data)

    def stream(self, seconds):
        self.s.can_receive(2)
        self.s.run_for(seconds)
        return self.s.can_receive(2)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", default=os.path.join(REPO, "build", "out", "opengk01.bin"))
    ap.add_argument("--a2l", default=os.path.join(REPO, "build", "out", "opengk01.a2l"))
    a = ap.parse_args()
    a2l = open(a.a2l, encoding="latin-1").read()
    lists = daq_lists(a2l)
    if not lists:
        sys.exit("no DAQ lists in %s" % a.a2l)
    m = Master(open(a.image, "rb").read())
    m.cro(0x01, 0x01, 0x00)                 # CONNECT, station 0001H
    m.cro(0x12, 0x02)                       # GET_SEED, DAQ
    m.cro(0x13, 0, 0, 0, 0)                 # UNLOCK
    bad = 0
    for d in lists:
        r = m.cro(0x14, d["list"], 0, d["can_id"] & 0xFF, d["can_id"] >> 8, 0, 0)
        ok = r[3] == d["length"] and r[4] == d["first_pid"]
        bad += not ok
        print("%-4s list %2d: GET_DAQ_SIZE %d ODTs, first PID %02XH (A2L %d, %02XH)"
              % ("ok" if ok else "FAIL", d["list"], r[3], r[4], d["length"], d["first_pid"]))
    m.s.write16(N_ENG, 0x1234)
    for d in lists:
        if d["cse"] > 6:                    # not a time unit: crank synchronous
            continue
        k = d["list"]
        one = "one ODT" in d["name"]
        m.cro(0x15, k, 0, 0)
        m.cro(0x16, 2, 0, N_ENG & 0xFF, N_ENG >> 8, 0, 0)
        m.cro(0x15, k, 1, 0)
        m.cro(0x16, 1, 0, 0x30, 0xC2, 0, 0)
        m.cro(0x06, 1, k, 1, d["raster"], 1, 0)        # START_STOP: start, last ODT 1
        frames = [f for f in m.stream(0.1) if f.id == d["can_id"]]
        m.cro(0x06, 0, k, 1, d["raster"], 1, 0)        # stop
        pids = [f.data[0] for f in frames]
        first = [f for f in frames if f.data[0] == d["first_pid"]]
        # 10 ms each: 10 events in 100 ms, each sending both ODTs or one in turn
        want = 10 if one else 20
        ok = (abs(len(frames) - want) <= 2 and set(pids) == {d["first_pid"], d["first_pid"] + 1}
              and all(bytes(f.data[1:3]) == b"\x34\x12" for f in first))
        bad += not ok
        print("%-4s list %2d: %d frames on %03XH in 100 ms (want %d), PIDs %s"
              % ("ok" if ok else "FAIL", k, len(frames), d["can_id"], want,
                 " ".join("%02X" % p for p in sorted(set(pids)))))
    cp = re.search(r"/begin CHECKSUM_PARAM\s+(\w+)\s+(\w+)", a2l)
    if not cp:
        sys.exit("no CHECKSUM_PARAM in %s" % a.a2l)
    block = int(cp.group(2), 0)
    image = open(a.image, "rb").read()
    for addr, n in ((0x90000, block), (0x9FFFF - block + 1, block), (0x94321, 7)):
        m.cro(0x02, 0, 0, *addr.to_bytes(4, "little"))              # SET_MTA 0
        r = m.cro(0x0E, *n.to_bytes(4, "little"))                   # BUILD_CHKSUM
        want = crc16(image[addr - 0x80000:addr - 0x80000 + n])
        got = r[4] | r[5] << 8
        ok = r[3] == 2 and got == want
        bad += not ok
        print("%-4s BUILD_CHKSUM %05XH+%02XH: %04XH (CRC-16 of the image %04XH)"
              % ("ok" if ok else "FAIL", addr, n, got, want))
    m.cro(0x02, 0, 0, *(0x90000).to_bytes(4, "little"))
    r = m.cro(0x0E, *(block + 1).to_bytes(4, "little"), err=True)
    ok = r[1] == 0x32
    bad += not ok
    print("%-4s BUILD_CHKSUM of %02XH bytes: error %02XH (A2L maximum %02XH)"
          % ("ok" if ok else "FAIL", block + 1, r[1], block))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
