"""asw/comm/comm_can1.c against the assembly it replaced (comm_can1.a66).

CAN1_Periodic_Task: the flag words random (lv_sched_diag_inh bit 0, the
ignition, the variant bits, the frames' enables lv_asr_req bits 11-15),
the CAN1 controller's registers and objects (0EF00H-0EFFFH) random, so
the objects are received or not and their arbitration is the expected
one in some runs (C1UAR1 0E087H, C1UAR2 3EH, C1UAR3 602AH), and compared
after (Case.memory; not the objects' TXRQ pairs, which the simulator
clears when a frame has gone out, so they depend on the call's length); the
frames received (0F83CH on) random; the
counters (timeouts, bus-off delay, the status multiplex) around their
limits, the torques 0, 1, -1 or random, the engine speed around its
saturation (3FFFH), the watchdog counter random; the DTC records
and the controller routines (CAN1_Rx_ReadObject, CAN1_Tx_SendObject,
CAN1_Init) as they are.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f12c090"

WORDS = ("lv_asr_req", "lv_asr_act", "lv_act_aj", "abs_def", "flags_fd8e", "lv_ecu_stat", "lv_can_bus_off_err",
         "kwp_prog_flags", "dtc_status_work", "dtc_ncpl_5_", "lv_cam_err", "lv_pl", "state_out_fault",
         "lv_lam_lim_1_err", "lv_ct", "lv_cdn_diag_maf_dif_ch_int", "obd_sf", "lv_cat_diag_inh_1", "dtc_nrdy_5_",
         "kwp_bitasm_scratch", "tqi_av", "tqi_av_ems", "tq_loss", "tqi_asr_req", "tqi_gs_req", "n_eng",
         "fco_word_1_", "ctr_igk_cyc_rbm", "ctr_cdn_obd_rbm", "n_tur_conv", "tqi_msr_req", "tqi_asr_slw_req",
         "can1_tq_scale_tmp")
BYTES = ("tqi_tcu_can", "tqi_tcs_can", "tqi_msr_can", "tq_intv_rel_err", "state_tq_intv", "dtc_done_can_bus_off", "dtc_done_timeout_tcu1",
         "dtc_done_timeout_tcs1", "dtc_done_p0700", "dtc_test_result", "vb", "n_32", "tar_gc", "can_gear_tcu", "swi_cc",
         "g_sel_disp", "f_tcu", "tcu_obd", "can_tcu_obd_status", "toil_gb", "wheel", "tqi_slw_tcs_can",
         "wheel_fl_tcs", "wheel_fr_tcs", "wheel_rl_tcs", "wheel_rr_tcs", "tqi_acor_can", "tqi_can", "tqfr_can",
         "vs", "ratio_tqi_bas_max_stnd", "can_ratio_tx", "can_statusmux_byte", "obd_ff_src", "tco",
         "maf_fac_alti_mmv", "conf_mil_fmy_sam", "tps", "tps_can", "amp_can", "tia", "state_dc_rbm", "tq_stnd")


def b(x):
    return bytes([x & 0xFF])


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def inputs(rng):
    v = {ram(n): w(rng.getrandbits(16)) for n in WORDS}
    # the torques at 0 and the engine speed at the frame's saturation in some runs
    for n in ("tqi_av", "tqi_av_ems", "tq_loss"):
        v[ram(n)] = w(rng.choice((0, 1, 0xFFFF, rng.getrandbits(16), rng.getrandbits(16))))
    v[ram("n_eng")] = w(rng.choice((0x3FFF, 0x4000, rng.getrandbits(14), rng.getrandbits(16))))
    for n in BYTES:
        v[ram(n)] = b(rng.choice((0, 0xFF, rng.getrandbits(8), rng.getrandbits(8))))
    can = bytearray(rng.getrandbits(8) for _ in range(0x100))
    for off, arb in ((0x12, 0xE087), (0x32, 0x602A), (0x22, 0x003E)):     # C1UAR1, C1UAR3, C1UAR2
        if rng.random() < 0.5:
            can[off:off + 2] = arb.to_bytes(2, "little")
    mx = {n: rng.getrandbits(8) for n in ("c_max_timeout_tcu1", "c_max_timeout_tcs1", "c_t_dly_min_can_diag")}
    abs_to = rng.getrandbits(8)
    v.update({
        0xEF00: bytes(can), 0xF832: bytes(rng.getrandbits(8) for _ in range(0x12)),
        ram("lv_sched_diag_inh"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
        ram("ctr_wdt_service"): w(rng.choice((0, 0x0B, 0x0D, 0x31, 999, 1000, rng.getrandbits(16)))),
        ram("ctr_can_tcu_to"): b(rng.choice((mx["c_max_timeout_tcu1"] - 1, 0, rng.getrandbits(8)))),
        ram("ctr_can_tcs_arb_to"): b(rng.choice((mx["c_max_timeout_tcs1"] - 1, 0, rng.getrandbits(8)))),
        ram("ctr_can_tcs_to"): b(rng.choice((0x31, 0x32, 0xFE, 0xFF, rng.getrandbits(8)))),
        ram("ctr_can_abs_to"): b(rng.choice((abs_to - 1, 0, rng.getrandbits(8)))),
        ram("ctr_can_busoff"): b(rng.choice((mx["c_t_dly_min_can_diag"] - 1, mx["c_t_dly_min_can_diag"],
                                             rng.getrandbits(8)))),
        ram("can_statusmux_div"): b(rng.choice((0, 0, 1, rng.getrandbits(8)))),
        ram("can_statusmux_idx"): b(rng.choice((0, 1, 2, 3, rng.getrandbits(8)))),
        ram("fmy_f_anz"): b(rng.randrange(6)), ram("fmy_s_f_anz"): b(rng.randrange(6)),
        ("linear", 0x90242): b(abs_to),
        "cal": {**{cal(n): b(x) for n, x in mx.items()},
                cal("c_tq_stnd"): b(rng.choice((0, 1, rng.getrandbits(8)))),
                cal("c_tq_intv_rel_err_max"): b(rng.getrandbits(8)),
                cal("c_vb_min_can_diag"): b(rng.getrandbits(8)), cal("c_n_min_can_diag"): b(rng.getrandbits(8)),
                cal("c_tps_max_can"): b(rng.getrandbits(8)), cal("c_tps_is_out"): b(rng.getrandbits(8)),
                cal("lc_inh_msr"): b(rng.choice((0, 0, 1))), cal("lc_tqi_msr_req_man"): b(rng.choice((0, 0, 1))),
                cal("c_tqi_msr_req_man"): w(rng.getrandbits(16)),
                cal("c_abc_inc_can_bus_off"): b(rng.getrandbits(8)), cal("c_abc_max_can_bus_off"): b(rng.getrandbits(8))},
    })
    return v


# each message object's TXRQ pair (MCR bits 13:12, its high byte's bits 5:4):
# the simulator (openc166 0.7.82) sends a requested frame after a frame's time
# and then clears it, so after the call it says how long the call took
TXRQ = {0xEF10 + 0x10 * k + 1: 0x30 for k in range(15)}

TESTS = [Case("CAN1_Periodic_Task", inputs, returns=(), runs=8000, memory=[(0xEF00, 0xF000)], memory_mask=TXRQ)]
