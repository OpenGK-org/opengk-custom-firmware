"""asw/comm/comm_can2_nm.c against the assembly it replaced (comm_ccp_3.a66).

Each function (far), the CCP callees as they are. The state machines
(can2_nm_state, can2_mode_check_state, can2_app_state each 0, 10H, 20H, 30H or random):
a message in RAM, its code and parameter bytes from the ones they look
for (2AH/16H/2DH/2FH/22H/14H/15H/30H; 3, 50H, 64H-67H, 6EH-70H, 8CH,
96H, the code flash's constant at 0A2432H) or random; the retry limit at
0A2431H around the count in half the runs; the key bytes at
0C508H 0FFH, 65H or random; ccp_engine_flags random. For 14H/15H the DAQ
list 0, 4, 5 or 6 (its callback, a far pointer in the table at 63CCH, is
called: lists 1 and 2 call the bootloader's transport layer, which loops
on random RAM, and list 3's pointer is 0). The copy: 0-8 bytes in RAM. Can2_BusOff_Timer_Task: the
session's timeout counter 0 or not.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "a64149e"

MSG = 0xE300
C2432 = 0xA2432


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def states(rng):
    v = {}
    for n in ("can2_nm_state", "can2_mode_check_state", "can2_app_state"):
        v[ram(n)] = w(rng.choice((0, 0x10, 0x20, 0x30, 0x20, rng.getrandbits(16))))
    v[ram("ccp_engine_flags")] = w(rng.getrandbits(16))
    v[0xC508] = bytes(rng.choice((0xFF, 0x65, 0x64, rng.getrandbits(8))) for _ in range(4))
    v[ram("can2_nm_own_state")] = bytes([rng.choice((0x66, 0x67, rng.getrandbits(8)))])
    e = rng.getrandbits(8)
    v[ram("can2_nm_own_miss")] = bytes([e])
    if rng.random() < 0.5:
        v[0xA2431] = bytes([rng.choice((e + 1, e + 2, e)) & 0xFF])    # the key's retry limit
    return v


def msg(rng):
    v = states(rng)
    m = bytearray(rng.getrandbits(8) for _ in range(8))
    m[0] = rng.choice((0x2C, 0x2A, 0x2A, 0x2A, 0x16, 0x2D, 0x2F, 0x22, 0x14, 0x15, 0x30, 0x2B, 0x23, rng.getrandbits(8)))
    if m[0] in (0x14, 0x15):
        m[2] = rng.choice((0, 4, 5, 6))
    else:
        m[2] = rng.choice((3, 0x50, 0x6E, 0x6F, 0x70, 0x8C, 0x96, 0, 1, 2, rng.getrandbits(8)))
    m[3] = rng.choice((0x64, 0x65, 0x66, 0x67, rng.getrandbits(8)))
    if m[0] == 0x2A and rng.random() < 0.6:
        k = rng.randint(0, 3)
        m[2] = k
        v[C2432] = bytes([rng.choice((k, k, k + 1))])
        m[3] = rng.choice((0x66, 0x66, 0x67, 0x64, 0x65))
        e = v[ram("can2_nm_own_miss")][0]
        v[0xA2431] = bytes([rng.choice((e + 1, e + 2, e)) & 0xFF])
    v["R12"] = MSG
    v[MSG] = bytes(m)
    return v


def entry(rng):
    v = states(rng)
    v["R12"] = rng.choice((0, 1, 2, rng.getrandbits(16)))
    return v


def submit(rng):
    v = states(rng)
    v["R12"] = rng.choice((0x6E, 0x6F, 0x70, rng.getrandbits(8)))
    return v


def move(rng):
    return {"R12": 0xE340 + rng.getrandbits(4), "R13": 0xE300 + rng.getrandbits(4), "R14": rng.randint(0, 8),
            0xE300: bytes(rng.getrandbits(8) for _ in range(32))}


def timeout(rng):
    v = states(rng)
    v[ram("can2_busoff_timer")] = w(rng.choice((0, 0, 1, rng.getrandbits(16))))
    return v


TESTS = [Case("Mem_Copy", move, returns=(), runs=500),
         Case("Mem_Copy_2", move, returns=(), runs=200),
         Case("Can2_NM_Init", states, returns=(), runs=200),
         Case("Can2_NM_Request", entry, returns=(), runs=2000),
         Case("Can2_NM_Event", msg, returns=(), runs=10000),
         Case("Can2_Mode_Check", msg, returns=(), runs=4000),
         Case("Can2_App_Event", msg, returns=(), runs=6000),
         Case("Can2_BusOff_Timer_Task", timeout, returns=(), runs=1000),
         Case("Can2_Set_Comm_Mode", submit, returns=(), runs=2000)]
