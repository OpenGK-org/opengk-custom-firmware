"""asw/comm/comm_nrc.c against the assembly it replaced (comm_nrc.a66).

Each function (far, from the KWP tables). Service 14h: the length 3 or
not, the request (at 0E500H) the group 0FF00H, 0000H, one bit off or
random; the adaptive reset's inputs random (its ring
indexes in range). The group check with R12 the
same groups; its result compared in RL4.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram                                          # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "4594e2d"     # last commit with the assembly version

REQ = 0xE500


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def group(rng):
    return rng.choice((0xFF00, 0x0000, 0xFF01, 0x0100, 0xFE00, rng.getrandbits(16)))


def ranges(rng):
    """the adaptive reset reaches DiagCP_Acq_Dtp and Calc_Fmy_Count, which
    loop over these: keep them in range"""
    return {ram("idx_cp_prs_ring"): bytes([rng.randrange(16)]), ram("fmy_f_anz"): bytes([rng.randrange(6)])}


def sid14(rng):
    g = group(rng)
    return {**ranges(rng), ram("kwp_msg_len"): w(rng.choice((3, 3, 3, 2, 4, rng.getrandbits(16)))),
            ram("kwp_req_ptr"): w(REQ), REQ: bytes([g >> 8, g & 0xFF]),
            ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000)}


def cmp(rng):
    return {**ranges(rng), "R12": group(rng), ram("lv_ecu_stat"): w(rng.getrandbits(16) & ~0x4000)}


TESTS = [Case("Set_kwp_nrc_052", returns=(), runs=50),
         Case("SetBits_kwp_comms_flags_05c", returns=(), runs=50),
         Case("KWP_SID14_ClearDiagnosticInformation", sid14, returns=(), runs=3000),
         Case("Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF", cmp, returns=("RL4",), runs=2000)]
