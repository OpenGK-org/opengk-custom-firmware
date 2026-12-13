"""asw/comm/comm_can2_tx.c against comm_seed.a66.

Can2_Drv_Transmit_Queued: the command at 0E300H pointing (+2) to a descriptor at
0E320H whose +4 is the response object at 0E340H and +8 the list's head
at 0E380H. The list's nodes are distinct words in 0E400H-0E4FEH, in
order, the last 0 (an empty list half the time); the key one of them or
another word there (it is read as the address of the response's data).
XP1IC's IE and GLVL random, compared after the call; IR clear (the
function sets IE, and a pending request would be taken).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from difftest import Case                                      # noqa: E402

REF = "e373062"


def rnd(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def unlock(rng):
    cmd = bytearray(rnd(rng, 16))
    cmd[2:4] = (0xE320).to_bytes(2, "little")
    desc = bytearray(rnd(rng, 16))
    desc[4:6] = (0xE340).to_bytes(2, "little")
    desc[8:10] = (0xE380).to_bytes(2, "little")
    area = bytearray(rnd(rng, 0x100))
    if rng.random() < 0.3:                                      # the data's byte 2: 1
        area[rng.randrange(0, 0x100)] = 1
    nodes = [] if rng.random() < 0.5 else sorted(rng.sample(range(0xE400, 0xE4F0, 2), rng.randint(1, 5)))
    key = rng.choice(nodes) if nodes and rng.random() < 0.4 else rng.randrange(0xE400, 0xE4F0, 2)
    if rng.random() < 0.2:
        area[key - 0xE400 + 2] = 1
    head = bytearray(rnd(rng, 2))
    chain = [0xE380] + nodes
    nxt = {a: b for a, b in zip(chain, nodes + [0])}
    for a, b in nxt.items():
        if a == 0xE380:
            head[:] = b.to_bytes(2, "little")
        else:
            area[a - 0xE400:a - 0xE3FE] = b.to_bytes(2, "little")
    cmd[6:8] = key.to_bytes(2, "little")
    return {"R12": 0xE300, 0xE300: bytes(cmd), 0xE320: bytes(desc), 0xE340: rnd(rng, 16),
            0xE380: bytes(head), 0xE400: bytes(area), "XP1IC": rng.choice((0, 0x40)) | rng.getrandbits(2)}


TESTS = [Case("Can2_Drv_Transmit_Queued", unlock, returns=("RL4", "XP1IC"), runs=500)]
