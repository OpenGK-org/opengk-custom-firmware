"""asw/comm/comm_ccp_2.c against comm_ccp_2.a66.

Each function (far), the CCP callees as they are (their calls and the
programming request at 0E156H compared). The command at 0E300H: its
operation 0 (the flags in byte 2 choosing), one of the services or
random; for GET_SEED/UNLOCK its +2 the descriptor at 0E320H (response
object 0E340H, an empty or one-node key list at 0E380H, the key 0E3C0H);
its words +4/+6 (the DAQ object bits) 0, 2-3 (list 0EH) or random. The
DAQ lists' pointer table at 0E18AH: 16 descriptors at 0E400H (16 bytes
each; the lookup's index 15, for bit 0, reads one past the 15 lists), +4 a message object in RAM at 0E600H, +6 a list's bytes at
0E500H (0-5). ccp_security_state 0, 20H, 30H or random; the flags words
random; XP1IC's IE and group random, its level 0 and IR clear (the
functions set IE, and the response a pending CAN request). The CAN controller at 0EE00H
(MOVE and CONNECT rebuild its objects) and XP1IC compared.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "cae3284"

CAN = [(0xEE00, 0xEF00)]
WATCH = ("CCP_Svc_Prog_DAQ", "CCP_Resp_Dispatch", "CCP_GetSeed_0x12", "CCP_Unlock_0x13", "CCP_GetCalPageStatus_0x1c",
         "CCP_Rebuild_CanDaqObjects", "CAN_wipe_recurring_msg_obj_from_buffer_")


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def ccp(rng):
    v = {}
    v[0xE18A] = b"".join(w(0xE400 + 16 * i) for i in range(16))
    desc = bytearray(rnd(rng, 16 * 16))
    for i in range(16):
        desc[16 * i + 4:16 * i + 6] = w(0xE600 + 16 * i)
        desc[16 * i + 6:16 * i + 8] = w(0xE500 + 8 * rng.randrange(0, 30))
    v[0xE400] = bytes(desc)
    v[0xE500] = bytes(rng.choice((0, 1, 2, 3, 4, 5, rng.getrandbits(8))) for _ in range(0x100))
    v[0xE600] = rnd(rng, 0x100)
    v[0xE16C] = rnd(rng, 0x1E)
    v[0xE156] = rnd(rng, 0x18)
    cmd = bytearray(rnd(rng, 16))
    op = rng.choice((0, 0, 0, 0x1A, 0x1B, 0x12, 0x13, 0x1C, 0x0B, 0x0A, 0x0C, 0x0D, 0x19, rng.getrandbits(8)))
    cmd[0] = op
    cmd[2] = rng.choice((0, 1, 2, 4, 8, rng.getrandbits(4), rng.getrandbits(8)))
    for o in (4, 6):
        cmd[o:o + 2] = w(rng.choice((0, 2, 3, 1 << rng.randrange(16), rng.getrandbits(16))))
    if op in (0x12, 0x13):
        cmd[2:4] = w(0xE320)
        cmd[6:8] = w(0xE3C0)
        d = bytearray(rnd(rng, 16))
        d[4:6] = w(0xE340)
        d[8:10] = w(0xE380)
        v[0xE320] = bytes(d)
        v[0xE380] = w(rng.choice((0, 0xE3A0)))
        v[0xE3A0] = w(0)
        v[0xE3C0] = rnd(rng, 16)
    v[0xE300] = bytes(cmd)
    v["R12"] = 0xE300
    v["R6"] = rng.getrandbits(16)                              # Conn_Security's result where no handler sets it
    v[ram("ccp_security_state")] = w(rng.choice((0, 0x20, 0x30, 0x20, 0x30, rng.getrandbits(16))))
    for n in ("sched_flags2", "can_sched_flags0", "can_sched_flags1", "can_sched_flags2",
              "ccp_daq_active_mask", "ccp_security_err_cnt", "ccp_daq_enable_flag", "ccp_fafc"):
        v[ram(n)] = rnd(rng, 2)
    v["XP1IC"] = rng.choice((0, 0x40)) | rng.getrandbits(2)
    return v


def look(rng):
    return {"R12": 0xE300, 0xE300: w(rng.choice((0, 1, 2, 3, 0x8000, 1 << rng.randrange(16), rng.getrandbits(16)))),
            "XP1IC": rng.choice((0, 0x40)) | rng.getrandbits(2)}


def case(f, runs, ret=("RL4", "XP1IC")):
    return Case(f, ccp, returns=ret, memory=CAN, watch=WATCH, runs=runs)


TESTS = [Case("CCP_Lookup_DaqObject_Idx", look, returns=("RL4", "XP1IC"), runs=500),
         case("CCP_Daq_SetPtr_0x0b", 500),
         case("CCP_Daq_Prepare_0x0a", 800),
         case("CCP_Daq_StartStop_0x0c", 500),
         case("CCP_Svc_Conn_Security", 4000, ret=("RL4", "XP1IC"))]
