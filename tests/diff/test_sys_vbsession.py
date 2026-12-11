"""Part of asw/sys/sys_combustion.c against sys_combustion.a66, which it came from.

ProgSession_StateMachine_VbGated: bl_prog_session_state 0-5 or random,
lv_sched_diag_inh 0, 1 or random, lv_ecu_stat random, the engine flags
(stop_eng, run_eng, syn_eng) 0, 1 or random, the run-on delay t_dly_run_on 0, 1
or random, the voltages (vb_avg, v_igk_avg: 4 x vb, v_igk) around the
calibrated windows and the fixed ones (0EH, 9); the callees as they are,
every call recorded in order (none takes arguments; the CP ring index and fault count in range
for DiagCP_Acq_Dtp and Calc_Fmy_Count); the word at 0FBF2H (a code address a
callee stores, L_A7370, which moves) left out.
Diag_IV_Combustion: the injector words, the stage words and the
dtc_cond_s1-s3 flags random; the output stages' diagnosis as it is.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "256a789"

CALLS = ("WRITE_EEPROM_TI_CO_IS", "CLR_DIAG_FD62_RETSTATUS", "SMARTRA_PHASE_SYNC", "VB_SUB",
         "ENGCRANK_STOPTIMINGCAPTURE", "ENGCRANK_ARMTIMINGCAPTURE", "ENGINJ_DISABLEOUTPUTS",
         "ENGINJ_ARMOUTPUTS", "ENGIGN_DISABLEOUTPUTS", "ENGIGN_ARMOUTPUTS", "FUELPUMP_OUT_1",
         "FUELPUMP_OUT_2", "FUELPUMP_OUT_3", "FUELPUMP_OUT_4", "FUELPUMP_OUT_5", "FUELPUMP_OUT_6",
         "CTL_FUELPUMP", "SET_FUELPUMP_LATCH", "SET_FUELPUMP_LATCH_2", "SET_FUELPUMP_RUNON",
         "SET_OUT_FUELREQ_4", "FUELCUT_TRAILTHROTTLE", "CALC_CRANK_ERR_LIH", "NOP_E5D32", "NOP_E5D34",
         "TAIL_F0A52CC_B26", "TAIL_F0C7B8C_D2C", "C_T_MAX_ECU_SUB")


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def volt(rng, lim):
    x = rng.choice(lim + (rng.getrandbits(8),)) + rng.choice((-1, 0, 0, 1))
    return (max(0, min(255, x)) << 2) | rng.getrandbits(2)


def session(rng):
    j, o1, o2, mx = (rng.getrandbits(8) for _ in range(4))
    lims = (j, o1, o2, mx, 0x0E, 9)
    return {ram("bl_prog_session_state"): b(rng.choice((0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, rng.getrandbits(8)))),
            ram("lv_sched_diag_inh"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
            ram("lv_ecu_stat"): w(rng.getrandbits(16)), ram("sched_flags"): w(rng.getrandbits(16)),
            ram("sched_flags2"): w(rng.getrandbits(16)),
            ram("stop_eng"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
            ram("run_eng"): b(rng.choice((0, 1, 1, rng.getrandbits(8)))),
            ram("syn_eng"): b(rng.choice((0, 1, rng.getrandbits(8)))),
            ram("t_dly_run_on"): w(rng.choice((0, 1, 2, rng.getrandbits(16)))),
            ram("vb_avg"): w(volt(rng, lims)), ram("v_igk_avg"): w(volt(rng, lims)),
            # callees reach DiagCP_Acq_Dtp and Calc_Fmy_Count, which need these in range
            ram("idx_cp_prs_ring"): b(rng.randrange(16)), ram("fmy_f_anz"): b(rng.randrange(6)),
            "cal": {cal("c_vb_min_jump"): b(j), cal("c_vb_min_obd1"): b(o1), cal("c_vb_min_obd2"): b(o2),
                    cal("c_vb_max_diag"): b(mx)}}


def iv(rng):
    v = {ram(n): w(rng.getrandbits(16)) for n in ("diag_fbaa", "diag_fba8", "dtc_cond_s1", "dtc_cond_s2",
                                                  "dtc_cond_s3")}
    for n in ("msk_cyl_inj_diag", "diag_iv", "msk_cyl_inj", "iv_diag_mis"):
        v[ram(n)] = b(rng.getrandbits(8))
    return v


# a callee stores the code address L_A7370 at 0FBF2H, which moves with the layout
TESTS = [Case("ProgSession_StateMachine_VbGated", session, returns=(), runs=10000,
              watch=tuple((c,) for c in CALLS),
              ram_mask=[(0xFBF2, 0xFBF4)]),
         Case("Diag_IV_Combustion", iv, returns=(), runs=5000)]
