"""asw/comm/comm_process.c against the assembly it replaced (comm_process.a66).

Each service (far) with the services it calls as they are, their inputs
drawn as their own tests draw them (test_comm_sid18, test_comm_m01,
test_comm_records, test_comm_m01_2, test_comm_scale); the request at
0E300H through kwp_req_ptr, its length around the accepted ones.
KWP_SIDBA_MfgReadDTC: the selector 0 or random, the group 0, FF00H or
other, the count in R6 (kwp_dtc_mem_sel neither 0 nor 1) and the buffer's limit
short in some runs. KWP_SID12_ReadFreezeFrameData: the record FFH, 0 or
random, the frame counter around its wrap, kwp_comms_flags random.
KWP_App_Process_Records_0a2ffc: modes 01/02, up to 6 PIDs; kwp_dtc_mem_sel 0 or
1 for mode 02, where the assembly passed on the R13 KWP_ReadRecord_Fmt2
left. KWP_App_Process_Records_0a31b0: modes 06/09, up to 6 ids.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
import test_comm_m01 as m01                                    # noqa: E402
import test_comm_m01_2 as m06                                  # noqa: E402
import test_comm_records as recs                               # noqa: E402
import test_comm_scale as m09                                  # noqa: E402
import test_comm_sid18 as sid18                                # noqa: E402

REF = "257b36d"

REQ, BUF = 0xE300, 0xE340


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def merge(*parts):
    """the generators' inputs, later ones winning, without their registers
    and requests, the calibration patches joined"""
    v, c = {}, {}
    for p in parts:
        for k, x in p.items():
            if k == "cal":
                c.update(x)
            elif not (isinstance(k, str) and k.startswith("R")) and k != REQ:
                v[k] = x
    if c:
        v["cal"] = c
    return v


def req(rng, body, length, fmt=None):
    v = {ram("kwp_req_ptr"): w(REQ), ram("kwp_buf_base"): w(BUF),
         REQ: bytes(body) + bytes(rng.getrandbits(8) for _ in range(8 - len(body))),
         ram("kwp_msg_len"): w(length), ram("kwp_nrc"): b(rng.getrandbits(8)),
         ram("kwp_comms_flags"): w(rng.getrandbits(16))}
    if fmt is not None:
        v[ram("kwp_record_fmt")] = b(fmt)
    return v


def sidba(rng):
    g = rng.choice((0, 0, 0, 0xFF00, 0xFF00, 0x00FF, 0xC000, 0x2000, 0x4000, rng.getrandbits(16)))
    body = (rng.choice((0, 0, 0, rng.getrandbits(8))), g >> 8, g & 0xFF)
    v = merge(sid18.memories(rng))
    v.update(req(rng, body, rng.choice((4, 4, 4, 4, 3, 5))))
    v.update({"R6": rng.randint(0, 5) | rng.getrandbits(8) << 8, "R7": rng.getrandbits(16),
              ram("kwp_buf_limit"): w(rng.choice((rng.randint(0, 20), 0x100)))})
    return v


def sid12(rng):
    body = (rng.choice((0xFF, 0xFF, 0, 0, rng.getrandbits(8))), rng.choice((0, 0, 0, rng.getrandbits(8))),
            rng.choice((0xFF, 0xFE, 0, 1, rng.getrandbits(8))))
    v = merge(recs.fmt2(rng))
    v[ram("obd_ff_mon_id")] = b(rng.choice((0x58, rng.randint(0, 0x65))))   # no FFH: a DTC here
    v.update(req(rng, body, rng.choice((3, 3, 3, 3, 2, 4))))
    return v


def records_12(rng):
    fmt = rng.choice((1, 1, 2, 2, 0, 3, rng.getrandbits(8)))
    n = rng.choice((1, 2, 3, 4, 5, 6, 7, 8))
    if fmt == 2:
        f = recs.fmt2(rng)
        f[ram("kwp_dtc_mem_sel")] = b(rng.choice((0, 1)))
        body = []
        for _ in range(4):
            body += [rng.choice(recs.PIDS + (rng.getrandbits(8),)), rng.choice((0, 0, 0, 1))]
    else:
        f = recs.fmt2(rng)
        body = [rng.choice(m01.PIDS + (rng.getrandbits(8),)) for _ in range(8)]
    v = merge(f, m01.inputs(rng)) if fmt != 2 else merge(m01.inputs(rng), f)
    v.update(req(rng, body[:8], n, fmt))
    v["R13"] = rng.getrandbits(16)
    return v


def record_37(rng):
    v = merge(recs.single(rng))
    v.update(req(rng, (), rng.choice((1, 1, 1, 0, 2)), rng.choice((3, 3, 7, 7, rng.getrandbits(8)))))
    return v


def record_04(rng):
    v = merge(recs.clear(rng))
    v.update(req(rng, (), rng.choice((1, 1, 1, 0, 2))))
    return v


def records_69(rng):
    fmt = rng.choice((6, 6, 9, 9, rng.getrandbits(8)))
    if fmt == 6:
        body = [rng.choice(m06.IDS + (rng.getrandbits(8),)) for _ in range(8)]
    else:
        body = [rng.choice((0, 2, 4, 6, 8, 1, rng.getrandbits(8))) for _ in range(8)]
    v = merge(m09.svc(rng), m06.inputs(rng))
    v.update(req(rng, body, rng.choice((1, 2, 3, 4, 5, 6, 7, 8)), fmt))
    return v


def frame(rng):
    v = merge(recs.fmt2(rng))
    v[ram("obd_ff_mon_id")] = b(rng.choice((0x58, rng.randint(0, 0x65))))   # no FFH: a DTC here
    v.update({"R12": BUF, "R13": rng.choice((0, 0, 0, 0x100, rng.getrandbits(16)))})
    return v


TESTS = [Case("KWP_SIDBA_MfgReadDTC", sidba, returns=(), runs=6000),
         Case("KWP_SID12_ReadFreezeFrameData", sid12, returns=(), runs=6000),
         Case("KWP_App_Process_Records_0a2ffc", records_12, returns=(), runs=8000),
         Case("KWP_App_Process_Record_0a312c", record_37, returns=(), runs=3000),
         Case("KWP_App_Process_Record_0a316a", record_04, returns=(), runs=1000),
         Case("KWP_App_Process_Records_0a31b0", records_69, returns=(), runs=8000),
         Case("KWP_ReadFreezeFrameRecord", frame, returns=("RL4",), runs=4000)]
