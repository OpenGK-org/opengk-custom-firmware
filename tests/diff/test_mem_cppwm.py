"""asw/mem/mem_cppwm.c against the assembly it replaced (mem_cppwm.a66).

The NVM block (page offset nvm_blk_off, page nvm_blk_pag) is in RAM (page 3,
0D400H): the two adaptation words at 1FAH, and at 1FEH mostly their
xor_routine sum (a reflected CRC-16 from 0FH with the table at 0A25F6H),
sometimes a wrong one. The configuration bytes and flags are random.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "8f70c01"     # last commit with the assembly version

BLK = 0xD400


def _table():
    for d in (os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),):
        img = open(os.path.join(d, "build/out/opengk01.bin"), "rb").read()
        return [int.from_bytes(img[0x225F6 + 2 * i:0x225F8 + 2 * i], "little") for i in range(256)]


TABLE = _table()


def crc(data):
    c = 0x0F
    for b in data:
        c = (c >> 8) ^ TABLE[(b ^ c) & 0xFF]
    return c


def inputs(rng):
    v = {ram("nvm_blk_off"): ((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))).to_bytes(2, "little"),
         ram("nvm_blk_pag"): (3).to_bytes(2, "little")}
    data = bytes(rng.getrandbits(8) for _ in range(4))
    s = crc(data) if rng.random() < 0.7 else rng.getrandbits(16)
    v[BLK + 0x1FA] = data + s.to_bytes(2, "little")
    for n in ("conf_cp", "conf_ad_rst"):
        v[ram(n)] = bytes([rng.choice((0, 0, 1, rng.getrandbits(8)))])
    for n in ("lv_pl", "lv_ecu_stat"):
        v[ram(n)] = (rng.getrandbits(16) & rng.getrandbits(16)).to_bytes(2, "little")
    return v


TESTS = [Case("CanPurge_Adapt_Flow", inputs, returns=(), runs=3000),
         Case("Reset_cppwm_ad_mem_ee0", inputs, returns=(), runs=50)]
