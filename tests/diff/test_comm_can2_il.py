"""asw/comm/comm_can2_il.c against the assembly it replaced (comm_ccp.a66).

Each function (far), the CCP callees as they are. Can2_Status_Dispatch: a
message in RAM, its code 0EH, 11H, 1DH-20H or random. Can2_IL_Service:
the service's state 0, 10H, 20H or random; the message's code 17H, 18H,
26H-29H, 0FH, 10H or random; for 26H-29H the DAQ list 0-5, the length
0-9 and +4 a DTO object in RAM (+2 1 in some runs); for 0FH/10H +2 a
request whose +6 is a list descriptor in RAM (its list 0-5, its address
0, one word of it 0, or random); the lists' states 0 or not. Can2_Init and Can2_Isr_Task: the RAM
random.
Reads past 0D7FFH (the bootloader's code mirrored there) see the same random
bytes in both images (_syms.mirror).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, mirror                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "ef1541c"

MSG, OBJ, REQ, DESC = 0xE300, 0xE340, 0xE360, 0xE380


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def resp(rng):
    m = bytearray(rng.getrandbits(8) for _ in range(8))
    m[0] = rng.choice((0x0E, 0x11, 0x1D, 0x1E, 0x1F, 0x20, rng.getrandbits(8)))
    return {"R12": MSG, MSG: bytes(m)}


def prog(rng):
    m = bytearray(rng.getrandbits(8) for _ in range(16))
    code = rng.choice((0x17, 0x18, 0x26, 0x27, 0x28, 0x29, 0x0F, 0x10, rng.getrandbits(8)))
    m[0] = code
    k = rng.randint(0, 5)
    if code in (0x26, 0x27, 0x28, 0x29):
        m[2] = k
        m[3] = rng.randint(0, 9)
        m[4:6] = w(OBJ)
    else:
        m[2:4] = w(REQ)
        m[4] = rng.randint(0, 9)
    obj = bytearray(rng.getrandbits(8) for _ in range(16))
    obj[2] = rng.choice((1, 1, 0, rng.getrandbits(8)))
    addr = rng.choice((0, 0, rng.getrandbits(16), rng.getrandbits(16) << 16, rng.getrandbits(32)))
    d = bytes([k]) + bytes(rng.getrandbits(8) for _ in range(3)) + addr.to_bytes(4, "little")
    st = bytes(rng.choice((0, 0, 1, 2, 4, rng.getrandbits(8))) for _ in range(6))
    return {**mirror(rng), "R12": MSG, MSG: bytes(m), OBJ: bytes(obj), REQ + 6: w(DESC), DESC: d, 0xC512: st,
            ram("can2_il_state"): w(rng.choice((0, 0x20, 0x20, 0x20, 0x10, rng.getrandbits(16))))}


TESTS = [Case("Can2_Init", returns=(), runs=200),
         Case("Can2_Isr_Task", returns=(), runs=500),
         Case("Can2_Status_Dispatch", resp, returns=(), runs=3000),
         Case("Can2_IL_Service", prog, returns=("RL4",), runs=6000)]
