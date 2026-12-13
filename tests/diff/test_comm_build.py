"""asw/comm/comm_build.c against the assembly it replaced (comm_build.a66).

Each function (far), the callees (the CCP service, the checksum, the
bootloader's transport layer) as they are. CCP_DAQ_BuildDTO: the list
0-5, the ODT pointer at one of the ODTs at 0E1BCH (their seven addresses
in RAM below 0D800H: random ones reach the stacks and the code flash,
which differ between the images), the count 0-10, ccp_engine_flags bit
11 set in most runs, the CAN objects' states (0E02AH on, +0BH) 3, 5 or
random. The callbacks and the negative response: the messages and flags
random. CCP_Init_Working_Page: bl_selftest bit 14 set in most runs; the checksum's
call recorded (its copy goes outside the compared RAM).
Can2_Diag_Tx_Confirm, Can2_Diag_Rx_Phys and Can2_Diag_Rx_Func aren't run: each passes its object number
to the bootloader's transport layer (CommObj_Tp_TxStateMachine at
08B0F6H, CommObj_Tp_OnRxFrame at 08A8A6H), which loops on random RAM in
both images (the C: MOV R12,#n and the call through ___c166_icall).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "0121282"

ODTS, OBJS = 0xE1BC, 0xE02A


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def odt(rng):
    return bytes((rng.getrandbits(8), rng.getrandbits(8))) + \
        b"".join(w(rng.randrange(0xC000, 0xD800)) for _ in range(7))


def objs(rng):
    out = bytearray()
    for _ in range(25):
        o = bytearray(rng.getrandbits(8) for _ in range(12))
        o[0x0B] = rng.choice((3, 3, 5, rng.getrandbits(8)))
        out += o
    return bytes(out)


def dto(rng):
    return {"R12": ODTS + 16 * rng.randrange(0, 40), "R13": rng.randint(0, 5),
            "R14": rng.choice((0, 1, 2, 3, 5, 10, rng.getrandbits(4))),
            ram("ccp_engine_flags"): w(rng.getrandbits(16) | rng.choice((0x800, 0x800, 0x800, 0))),
            OBJS: objs(rng), ODTS: b"".join(odt(rng) for _ in range(50))}


def flags(rng):
    return {ram("ccp_engine_flags"): w(rng.getrandbits(16)),
            ram("bl_selftest"): w(rng.getrandbits(16) | rng.choice((0x4000, 0x4000, 0x4000, 0)))}


TESTS = [Case("CCP_DAQ_BuildDTO", dto, returns=("RL4",), runs=5000),
         Case("Can2_Init_Tx_Records", returns=(), runs=50),
         Case("Call_Can2_Init_Tx_Records", returns=(), runs=50),
         Case("CCP_Send_CRM", returns=(), runs=100),
         Case("CCP_Init_Working_Page", flags, returns=(), runs=200, watch=("CCP_COPY_REF_PAGE",)),
         Case("Can2_CCP_CRO_Received", flags, returns=(), runs=1000),
         Case("Can2_CCP_DAQ_Sent", flags, returns=(), runs=200),
         Case("Can2_CCP_Send_CRM_Task", flags, returns=(), runs=1000)]
