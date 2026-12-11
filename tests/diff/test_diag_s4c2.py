"""asw/diag/diag_s4c2.c against the assembly it replaced (diag_s4c2.a66).

The NVM block (nvm_blk_off/f892) is in RAM at 0E000H (page 3, clear of the
freeze frames at 0D676H..0D719H; the offset's bits 14/15 either way):
the readiness and frame block 4C2H..567H mostly with its xor_routine sum
at 568H (see test_mem_cppwm), its frames' byte 4 with bit 6 set or not,
the stored DTC list (210H: 0-8 entries) and the freeze-frame list
(0C3DBH, fmy_f_anz 0-5 as the firmware keeps it) mostly the DTCs with
frames: 71-74 (flag 20H, slots 0-3 in Get_DTC_StatusBits' table) and 36,
23 (flag 40H, slots 4/5), else others below 60H; the OBD frame's DTC
(564H: 58H, one in the list, or another). The RAM frames' byte 4
likewise. The reset switches random; Get_DTC_StatusBits runs as it is.
The saves compare every elevated write (watch). No DTC with flag 40H
sits in slot 6, so the 4-5 range check is not exercised above 5.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "da6486e"     # last commit with the assembly version

BLK = 0xE000


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


FRAMED = (71, 72, 73, 74, 36, 23)


def frames(rng, n):
    """n 8-byte frames, byte 4 with bit 6 set or clear"""
    out = bytearray(rng.randbytes(8 * n))
    for i in range(n):
        out[8 * i + 4] = rng.choice((0x40, 0, rng.getrandbits(8)))
    return bytes(out)


def inputs(rng):
    blk = bytearray(rng.randbytes(0xA6))                       # 4C2H..567H
    blk[0x4D2 - 0x4C2:0x4D2 - 0x4C2 + 0x40] = frames(rng, 8)    # 4D2H..511H
    blk[0x512 - 0x4C2:0x512 - 0x4C2 + 0x30] = frames(rng, 6)    # 512H..541H
    ids = [rng.choice(FRAMED + (rng.randrange(0x60),)) for _ in range(8)]
    n = rng.choice((0, 1, 3, 8, rng.randrange(9)))
    blk[0x564 - 0x4C2] = rng.choice((0x58, ids[0], rng.randrange(0x60)))
    blk[0x566 - 0x4C2] = rng.choice((0x10, 0x50, rng.getrandbits(8)))
    s = crc(bytes(blk)) if rng.random() < 0.8 else rng.getrandbits(16)
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         BLK + 0x210: b(n) + bytes(ids),
         BLK + 0x4C2: bytes(blk) + w(s),
         BLK + 0x5DC: rng.randbytes(0x52),
         0xD676: rng.randbytes(0x24),
         0xD69A: frames(rng, 14),
         ram("fmy_f_anz"): b(rng.randrange(6)),
         0xC3DB: bytes(rng.choice(FRAMED + (rng.randrange(0x60),)) for _ in range(5)),
         ram("obd_ff_mon_id"): b(rng.choice((0x58, ids[0], rng.randrange(0x60)))),
         ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~(4 if rng.random() < 0.8 else 0)),
         ram("lv_pl"): w(rng.getrandbits(16) & ~(0x1000 if rng.random() < 0.8 else 0)),
         ram("obd_sf"): w(rng.getrandbits(16))}
    return v


EW = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15"),)
TESTS = [Case("NVM_Restore_s4c2", inputs, returns=(), runs=3000),
         Case("NVM_Save_s210b", inputs, returns=(), runs=500, watch=EW),
         Case("NVM_Save_s5dc", inputs, returns=(), runs=200, watch=EW)]
