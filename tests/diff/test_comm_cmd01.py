"""asw/comm/comm_cmd01.c against the assembly it replaced (comm_cmd01.a66,
comm_flash.a66, comm_flash_2.a66 ... comm_flash_8.a66).

CCP_Dispatch (far): ccp_connected 1 in most runs, 0 or random; the
command 01H-23H or random; the CRO's length 0-8 around each command's; the request bytes (dl_buf, data1-data5 at 0D782H) small,
0 or random, shaped per command in some runs: the download address
(ccp_mta0_lo/ccp_mta0_hi, a linear address) in the regions of the code
flash's tables at 4CF2H/4D1AH, in RAM where the writes are compared
(0CED4H-0CED7H for a download; any of the RAM ranges for an upload) or
the calibration, or anywhere the images agree (the calibration, RAM; not
the bootloader since it is being rewritten, Phase 4); the region mask's bits, lv_cp_act's, the DAQ
lists' states and their ODTs, the CCP calls' state (ccp_seed_res, ccp_res_avail)
random or the values looked for. The callees (the region and CRC
checks, Interp_Scale_Buffer, the bootloader's session check) as they
are. CCP_Start and Task_Queue_Requests (far): their flags random, the
event queues full or not. Interp_Scale_Buffer's calls are recorded:
it writes the flash, which isn't compared. The word at 0A0CE2H (the
identification record's page) is patched to the original's 28H in both
images.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "e41cde3"

REQ = 0xD782                                    # dl_buf, data1-data5
LEVEL = {1: 4, 2: 8, 3: 2, 4: 3, 5: 4, 6: 8, 7: 6, 8: 3, 9: 2, 12: 3, 13: 2, 14: 6, 15: 8, 17: 2, 18: 2,
         19: 6, 20: 8, 21: 5, 22: 8, 23: 2, 27: 4, 33: 4, 35: 8}
# the code flash's command table (4FA2H) and the lists' ODT bases and counts
# (4F56H + 6 k), as the image has them
CMDS = (0x01, 0x02, 0x03, 0x04, 0x1E, 0x1F)
ODT_BASE = (0xE1BC, 0xE24C, 0xE2DC, 0xE36C, 0xE3FC, 0xE48C)
ODT_N = (9, 9, 9, 9, 9, 8)
ADDRS = (0x9FFFB, 0x9000B, 0x9FFFA, 0xCED4, 0xCED5, 0xCED6, 0xCED7, 0xE300, 0xC100, 0xF400, 0x90000, 0x90004, 0x82000, 0xCEC6)


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def mapped(rng):
    # an address the two images agree on: the calibration or RAM (the
    # application's code and tables differ, and the bootloader's since its
    # rewrite started; outside the memory map the simulator reads the open
    # bus, whatever each image fetched last)
    return rng.choice((rng.randrange(0x90000, 0xA0000), rng.randrange(0xC000, 0xD800), rng.randrange(0xE000, 0xE800)))


def queues(rng):
    v = {}
    for q in ("lo", "hi"):
        wr = rng.getrandbits(5)
        v[ram("tq_%s_wr" % q)] = b(wr)
        v[ram("tq_%s_rd" % q)] = b(rng.choice(((wr + 1) & 0x1F, rng.getrandbits(5))))
    v[ram("kwp_prog_flags")] = w(rng.getrandbits(16) & ~rng.choice((0x100, 0x100, 0)))
    return v


def svc(rng):
    v = queues(rng)
    cmd = rng.choice(tuple(range(1, 0x24)) + (0x10, 0x11, 0x12, 0x13, 0x0E, 0x15, 0x16, 0x21, 0x23, rng.getrandbits(8)))
    lvl = LEVEL.get(cmd, 4)
    req = bytearray(rng.choice((0, 1, 2, 4, 5, 6, rng.getrandbits(3), rng.getrandbits(8))) for _ in range(6))
    if rng.random() < 0.5:
        req[1] = 0
    if cmd in (15, 22):                             # data2-data5: an address
        req[2:6] = rng.choice(ADDRS + (0x9335C, mapped(rng))).to_bytes(4, "little")
        req[1] = rng.choice((0, 0, 1))
    if cmd in (2, 7) and rng.random() < 0.6:
        req[1], req[2], req[3] = rng.choice(((0, 1, 0), (0, rng.getrandbits(8), rng.getrandbits(8))))
    if cmd == 33:
        req[0] = rng.choice((0x12, 0x13, 0x14, 0x15, 0x15, 0x16, 0x11, rng.getrandbits(8)))
    if cmd == 3 and rng.random() < 0.6:             # a download into RAM: 1-4 bytes at 0CED4H-0CED7H
        req[0] = rng.choice((1, 2, 3, 4, 4, 2))
    if cmd == 14 and rng.random() < 0.5:            # the CRC's length at its limit
        req[0:4] = rng.choice((0x80, 0x7F, 0x81, 0x100)).to_bytes(4, "little")
    if cmd == 6 and rng.random() < 0.6:             # a known command and its list's ODT count
        k = rng.randrange(6)
        req[1] = req[3] = CMDS[k]
        req[0] = rng.choice((1, 2))
        req[2] = rng.choice((ODT_N[k], ODT_N[k] - 1, ODT_N[k] + 1))
        req[4], req[5] = rng.getrandbits(8) | 1, rng.getrandbits(8)       # the ODT word, not 0
    if cmd == 12:
        req[0] = rng.choice((0x40, 0x44, 0x04, 0x47, 0xC7, rng.getrandbits(8)))
    if cmd == 18:
        req[0] = rng.choice((1, 2, 0x40, 0, 3, rng.getrandbits(8)))
    if cmd in (6, 20, 21):
        req[0 if cmd != 6 else 1] = rng.choice((0x00, 0x01, 0x02, 0x10, rng.getrandbits(8)))
    a = rng.choice(ADDRS + (mapped(rng),))
    if cmd == 3 and rng.random() < 0.6:
        a = rng.choice((0xCED4, 0xCED4, 0xCED6, 0xCED5))
    lists = bytes(rng.choice((0, 0, 1, 2, 3, rng.getrandbits(8))) if j % 8 == 0 else rng.getrandbits(8)
                  for j in range(48))
    odts = bytes(rng.choice((0, 0x10, 0x21, 0x13, rng.getrandbits(8))) if j % 16 == 0 else rng.getrandbits(8)
                 for j in range(0xE50C - 0xE1BC))
    c36b = rng.choice((1, 1, 1, 1, 0, rng.getrandbits(8)))
    if c36b == 0 and rng.random() < 0.7:            # before the session: 01H/05H, the session request
        cmd = rng.choice((1, 5))
        req[0], req[1] = rng.choice(((1, 0), (1, 0), (0, 1), (2, 0)))
    v.update({ram("ccp_connected"): b(c36b),
              ram("ccp_cro_cmd"): b(cmd),
              ram("ccp_cro_dlc"): b(rng.choice((lvl, lvl, lvl - 1, lvl + 1, 8, rng.randint(0, 9)))),
              REQ: bytes(req),
              ram("ccp_mta0_lo"): w(a), ram("ccp_mta0_hi"): w(a >> 16),
              ram("ccp_prot_mask"): b(rng.choice((0xFF, 0x43, 0x41, 0x02, 0x40, rng.getrandbits(8)))),
              ram("lv_cp_act"): w(rng.getrandbits(16)),
              ram("ccp_engine_flags"): w(rng.getrandbits(16)),
              ram("ccp_daq_size_msk"): w(rng.choice((0x3F, rng.getrandbits(16)))),
              ram("ccp_seed_res"): b(rng.choice((1, 2, 0x40, 0, rng.getrandbits(8)))),
              ram("ccp_res_avail"): b(rng.choice((0x43, 2, 0xFF, rng.getrandbits(8)))),
              ram("ccp_daq_ptr_list"): b(rng.randint(0, 5)), ram("ccp_daq_ptr_odt"): b(rng.randint(0, 8)),
              ram("ccp_daq_ptr_elem"): b(rng.choice((0, 1, 2, 6, 7, rng.getrandbits(8)))),
              0xE50C: lists, 0xE1BC: odts})
    if cmd == 22 and rng.random() < 0.6:            # the ODT entry the request extends, full or not
        k, f = rng.randrange(6), rng.randint(0, 7)
        e = rng.randrange(ODT_N[k])
        n = req[0]
        v[ram("ccp_daq_ptr_list")], v[ram("ccp_daq_ptr_odt")], v[ram("ccp_daq_ptr_elem")] = b(k), b(e), b(f)
        lists = bytearray(lists)
        lists[8 * k] = 0
        v[0xE50C] = bytes(lists)
        odts = bytearray(odts)
        odts[ODT_BASE[k] + 16 * e - 0xE1BC] = f << 4 | (rng.choice((7 - n, 8 - n, 6 - n, 0)) & 15)
        v[0xE1BC] = bytes(odts)
    # the identification record's page and count as the original has them (the
    # reference commit built 2AH there, a word misread as a code pointer)
    v[0xA0CE2] = bytes((0x28, 0x00, 0x0C, 0x00))
    return v


def init(rng):
    v = queues(rng)
    v.update({ram("bl_selftest"): w(rng.getrandbits(16)), ram("ccp_resume"): b(rng.choice((0, 1, rng.getrandbits(8)))),
              0xE50C: bytes(rng.choice((0, 1, 3, rng.getrandbits(8))) for _ in range(48))})
    return v


def log(rng):
    v = queues(rng)
    v[ram("sched_flags2")] = w(rng.getrandbits(16))
    return v


TESTS = [Case("CCP_Dispatch", svc, returns=(), runs=20000, watch=("INTERP_SCALE_BUFFER",)),
         Case("CCP_Start", init, returns=(), runs=1000),
         Case("Task_Queue_Requests", log, returns=(), runs=500)]
