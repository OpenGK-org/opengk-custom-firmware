"""asw/hi/hi_req.c against the assembly it replaced (hi_req.a66).

CAN_Init_Task: the ring indexes are random (full and not), the gates
random.

Set_Out_FuelReq_3 isn't run: on random RAM its 66 initialisations end up
looping on the bootloader's checksum step (0888xxH) in the assembly too.
It is a straight list of calls with four plain statements between them;
its 66 calls were compared with the assembly's in order (identical,
2026-12-01), and the compiler can't move the stores across the calls.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4e98b67"     # last commit with the assembly version


def inputs(rng):
    w = rng.randrange(32)
    return {ram("tq_hi_wr"): bytes([w]),
            ram("tq_hi_rd"): bytes([rng.choice(((w + 1) & 31, rng.randrange(32), rng.getrandbits(8)))]),
            ram("lv_sched_diag_inh"): bytes([rng.getrandbits(8)]),
            ram("dbc_rly_efp"): bytes([rng.choice((0, 1, 2, 3, rng.getrandbits(8)))]),
            ram("lv_ecu_stat"): 0,
            ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]),
            ram("fmy_f_anz"): bytes([rng.randrange(6)]),
            ram("crc_status"): 0}


TESTS = [Case("CAN_Init_Task", inputs, returns=(), runs=1000)]
