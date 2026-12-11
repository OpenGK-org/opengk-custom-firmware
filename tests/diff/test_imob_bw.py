"""asw/imob/imob_bw.c against the assembly it replaced (imob_bw.a66).

The NVM block at 0E000H (page 3; nvm_blk_off's offset with or without the
page bits) with its three key copies at 102H, 138H and 16EH: all erased
(FFh), equal, or with bytes differing in one copy, two or all three. The
key table they vote into (0CA08H-0CA3CH) holds the block signature, the
RAM state and the defaults, so the copies carry those values: the
signature 39h, ACh or random, the state 0-5 or random, the defaults
around the counters. The status copy at 0E7E2H (n_32, vs, the status
word, the learnt-key count, the counters) with its checksum right, wrong
or 0 (and in some runs a block whose checksum is 0); the session bit
(lv_ecu_stat bit 0) and lv_conf_mis bit 8 either way, the speeds on the
security check's limits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "aa7b3ff"     # last commit with the assembly version

BLK = 0xE000


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    c = {}
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3)}
    # the values the comparisons meet: the security check's speeds against
    # their limits, the defaults against the NVM copy's counters
    vs, n = rng.getrandbits(8), rng.getrandbits(8)
    c[cal("c_vs_secu_1_imob")] = b(rng.choice((vs, vs - 1, rng.getrandbits(8))))
    c[cal("c_n_secu_1_imob")] = b(rng.choice((n, n - 1, rng.getrandbits(8))))
    x, c1, c2 = rng.getrandbits(8), rng.getrandbits(8), rng.getrandbits(8)
    learn = rng.choice((x, x - 1, x + 1)) & 0xFF
    dflt = (x, (c1 + rng.choice((-1, 0, 1))) & 0xFF, (c2 + rng.choice((-1, 0, 1))) & 0xFF)
    state = rng.choice((0, 1, 1, 2, 3, 4, 5, rng.getrandbits(8)))
    sig = rng.choice((0x39, 0xAC, 0xAC, rng.getrandbits(8)))
    # the key table (0CA08H-0CA3CH) holds the signature (+0), the state
    # (+14H), the default count (+15H) and counters (+23H/+24H): the vote
    # writes them, so the copies carry these values too
    v[ram("imob_eeprom_block_sig")] = b(sig)
    v[ram("imob_data_ram_state_imob")] = b(state)
    v[ram("key_nr_learn_dflt_imob")] = b(dflt[0])
    v[ram("ctr_dflt_imob_1")] = b(dflt[1])
    v[ram("ctr_dflt_imob_2")] = b(dflt[2])
    if rng.random() < 0.15:
        copies = [b"\xff" * 0x35] * 3
    else:
        base = bytearray(rng.getrandbits(8) for _ in range(0x35))
        base[0], base[0x14], base[0x15], base[0x23], base[0x24] = sig, state, dflt[0], dflt[1], dflt[2]
        copies = [bytearray(base) for _ in range(3)]
        for _ in range(rng.choice((0, 0, 1, 3, 10))):
            k = rng.randrange(0x35)
            for j in rng.sample(range(3), rng.choice((1, 2, 3))):
                copies[j][k] = rng.getrandbits(8)
    v[BLK + 0x102] = bytes(copies[0])
    v[BLK + 0x138] = bytes(copies[1])
    v[BLK + 0x16E] = bytes(copies[2])
    # the status copy at 0E7E2H: n_32, vs, the status word, the learnt-key
    # count, the two counters, one more byte; its checksum last
    nv = bytes([n, vs]) + w(rng.getrandbits(16)) + bytes([learn, c1, c2, rng.getrandbits(8)])
    if rng.random() < 0.15:
        # a block whose checksum is 0 (its CRC in the last two bytes)
        nv = nv[:6] + w(crc(nv[:6]))
    v[0xE7E2] = nv
    v[ram("cks_imob_nvm")] = w(rng.choice((crc(nv), crc(nv), 0, rng.getrandbits(16))))
    v[ram("lv_ecu_stat")] = w(rng.getrandbits(16) | (1 if rng.random() < 0.7 else 0))
    for n_ in ("lv_conf_mis", "lv_fmy_imob", "imob_bw", "state_out_req", "bl_mode_status_flags"):
        v[ram(n_)] = w(rng.getrandbits(16))
    v["cal"] = c
    return v


TESTS = [Case("Imob_Init", inputs, returns=(), runs=5000)]
