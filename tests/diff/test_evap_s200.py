"""asw/evap/evap_s200.c against the assembly it replaced (evap_s200.a66).

The NVM block (nvm_blk_off/f892) is in RAM (page 3, 0D400H; the offset's bits
14/15 either way): 14 counter bytes at 200H mostly with their xor_routine
sum at 20EH (see test_mem_cppwm); the reset switch 0 or 1. The save compares
every elevated write (watch, with the sum in its stack word; bl_exec_src_ptr
is left out: the C's stack frame is not the assembly's). The counters at
0FEH, 0FFH or random; the diagnosis state on each tested value; idle time,
ambient, coolant, start time and the interruption flags around their limits
(set in calibration).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402
from test_mem_cppwm import crc                                 # noqa: E402

REF = "3c3fed1"     # last commit with the assembly version

BLK = 0xD400


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def inputs(rng):
    data = bytes(rng.getrandbits(8) for _ in range(14))
    s = crc(data) if rng.random() < 0.8 else rng.getrandbits(16)
    tis, tmin, tmax = rng.getrandbits(16), rng.getrandbits(8), rng.getrandbits(8)
    v = {ram("nvm_blk_off"): w((BLK & 0x3FFF) | rng.choice((0, 0x4000, 0xC000))), ram("nvm_blk_pag"): w(3),
         BLK + 0x200: data + w(s),
         0xC3A2: bytes(rng.choice((0xFE, 0xFF, rng.getrandbits(8))) for _ in range(14)),
         ram("state_diagcp"): b(rng.choice((0, 9, 0x0A, 0x0B, 0x0C, 0x0D, rng.getrandbits(8)))),
         ram("t_is"): w(rng.choice((tis, tis + 1, rng.getrandbits(16)))),
         ram("lv_cp_d030"): w(rng.choice((tis, tis + 1, rng.getrandbits(16)))),
         ram("tam"): b(rng.choice((tmin, tmin + 1, tmax, tmax - 1, rng.getrandbits(8)))),
         ram("tco"): b(rng.getrandbits(8)), ram("t_ast"): w(rng.getrandbits(16)),
         ram("t_pl_diagcp"): w(rng.choice((0, 1, rng.getrandbits(16)))),
         ram("intr_state_diagcp"): w(rng.getrandbits(16)),
         "cal": {cal("c_t_is_rbm"): w(rng.choice((tis, tis - 1, rng.getrandbits(16)))),
                 cal("c_tam_min_evap_rbm"): b(tmin), cal("c_tam_max_evap_rbm"): b(tmax),
                 cal("lc_ctr_evap_rst"): b(rng.choice((0, 0, 1)))}}
    for n in ("lv_ecu_stat", "obd_sf", "lv_diagcp_cdn_nok"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.7:
        v[ram("obd_sf")] = w(int.from_bytes(v[ram("obd_sf")], "little") | 0x2000)
        v[ram("lv_diagcp_cdn_nok")] = w(int.from_bytes(v[ram("lv_diagcp_cdn_nok")], "little") & ~0x1000)
    return v


M = [(0xE7A4, 0xE7A6)]
EW = (("ELEVATED_WRITE_ROUTINE_PRG_ZONE_WRAPPER", "R14", "R15", "bytes"),)
TESTS = [Case("Restore_Evap_Ctrs", inputs, returns=(), runs=2000),
         Case("NVM_Save_s200", inputs, returns=(), runs=300, ram_mask=M, watch=EW),
         Case("DiagCP_Evap_Counters", inputs, returns=(), runs=8000)]
