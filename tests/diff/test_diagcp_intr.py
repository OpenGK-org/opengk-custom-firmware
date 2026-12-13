"""asw/diagcp/diagcp_intr.c against the assembly it replaced (diagcp_intr.a66,
diagcp_cp.a66, dtp_st6.a66, diagcp_st7.a66 and vap.a66).

Through the dispatcher alone: the arms of the assembly ended in vap.a66's
DiagCP_State_Nop, which popped the dispatcher's R8/R9 and returned far for it, so
they can't be called on their own. state_diagcp 0-16 or random. In most
runs the interruption state is clear (no fault bits, the purge and lambda
ready, no speed), so the state's arm runs. Biased: the timer flags (ratio-2
bits 8/9, nok 9/10), the pressure watch's limits (always, never or random),
the pressure against each threshold, the noise counters against theirs,
the integration counter against its total, the mechanics counter, the
evacuation's rise (flow at its set point, the hold timer 0-2), the four
leak DTC records' status bytes (0, 3 or random), the lambda shift against
the vapour check's band, its flows 0 or not, the timers 0 or on their
limits. Besides the mixed case, one case per arm state with its preconditions
met in most runs: the slope made exact (one sample, the step's divisor 1,
its limits on the result), the base model 0 against its minimum, the air
mass filter on maf_word, the evacuation's rise on its thresholds, the
diameter map constant against its windows, the vapour check's set-point
map constant against the flow and the lambda shift on its bands.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "f1b4925"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def near(rng, x, bits=16):
    return rng.choice((x, x + 1, x - 1, rng.getrandbits(bits)))


def s16(rng):
    return rng.choice((rng.randint(-0x8000, 0x7FFF), rng.randint(-300, 300)))


def inputs(rng, focus=None):
    c, v = {}, {}
    st = focus if focus is not None else rng.choice(tuple(range(17)) + (1, 6, 8, 8, 9, 10, 14, 14, 15, rng.getrandbits(8)))
    v[ram("state_diagcp")] = b(st)
    # the interruption state: clear in most runs
    if focus is not None or rng.random() < 0.85:
        for k in ("lv_cam_err", "lv_lam_lim_1_err", "lv_ecu_err"):
            v[ram(k)] = w(0)
        v[ram("lv_dur_igc_0_err")] = w(rng.getrandbits(16) & 0x1F00)
        v[ram("dtc_abc_dtp_con")] = b(0)
        v[ram("lv_er_carb_b4")] = w(rng.getrandbits(16) & ~0x10)
        v[ram("lv_cps_err")] = w(rng.getrandbits(16) & ~0xC0B0)
        v[ram("lv_ecu_stat")] = w((rng.getrandbits(16) | 0x1000) & ~0x4000)
        v[ram("lv_cp_set_close")] = w(rng.getrandbits(16) & ~0x40)
        v[ram("lam_bank_1_lam_up_lam_up_carrier")] = w(rng.getrandbits(16) | 1)
        v[ram("tam_min_diagcp")] = b(0xFF)
        v[ram("cl_mmv_diagcp")] = w(0)
        v[ram("vs_rr")] = b(0)
    else:
        v[ram("lv_ecu_stat")] = w(rng.getrandbits(16) & ~0x4000)
    # the flag words
    r2 = rng.getrandbits(16)
    v[ram("lv_err_maf_tps_ratio_2")] = w(r2)
    v[ram("lv_diagcp_cdn_nok")] = w(rng.getrandbits(16))
    v[ram("lv_act_diagcps")] = w(rng.getrandbits(16))
    v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(rng.getrandbits(16) | (0x4000 if rng.random() < 0.85 else 0))
    v[ram("intr_state_diagcp")] = w(rng.getrandbits(16))
    v[ram("eol_state_diagcp")] = b(rng.choice((1, 0, 2, rng.getrandbits(8))))
    # the pressure watch: always, never or random
    for k in ("c_dtp_dyw_1", "c_dtp_dyw_2", "c_dtp_dyw_3", "c_dtp_dyw_4"):
        c[cal(k)] = w(rng.choice((0xFFFF, 0xFFFF, 0xFFFF, 0, rng.getrandbits(16))))
    # the pressure and its thresholds
    p, mv = s16(rng), s16(rng)
    v[ram("dtp_sword")] = w(p)
    v[ram("dtp_mv")] = w(mv)
    v[ram("dtp_sword_old")] = w(near(rng, p))
    for k in ("c_hys_neg_dtp_diagcp", "c_dtp_dif_min_diagcp", "c_dtp_dif_diagcp", "c_dtp_mv_min_diagcp",
              "c_dtp_diagcp", "c_dtp_dif_cps_diagcp", "c_dtp_mv_evac_thd"):
        c[cal(k)] = w(near(rng, mv))
    c[cal("c_hys_pos_dtp_diagcp")] = w(near(rng, p))
    if rng.random() < 0.3:
        c[cal("c_hys_neg_dtp_diagcp")] = w(near(rng, p))
    v[ram("dtp_max_prs_dyn")] = w(near(rng, p))
    v[ram("dtp_min_prs_dyn")] = w(near(rng, p))
    # the noise counters
    n9a, n99 = rng.choice((0, 1, 2, 3, rng.getrandbits(8))), rng.choice((0, 1, 2, rng.getrandbits(8)))
    v[ram("ctr_dtp_rec_diagcp")] = b(n9a)
    v[ram("ctr_prs_dyn_ok_diagcp")] = b(n99)
    c[cal("c_max_prs_dyn_diagcp")] = b(near(rng, n9a + 1, 8))
    c[cal("c_min_prs_dyn_diagcp")] = b(near(rng, n99 + 1, 8))
    c[cal("c_max_dtp_rec_diagcp")] = b(near(rng, n9a, 8))
    c[cal("c_dtp_slop_max")] = w(rng.choice((0, 1, 4, 100, rng.getrandbits(15))))
    c[cal("c_dtp_slop_min")] = w(s16(rng))
    c[cal("c_dtp_dif_max_diagcp")] = w(rng.choice((0, 50, s16(rng))))
    # the integration
    tot = rng.getrandbits(rng.choice((3, 8, 16)))
    v[ram("tot_sum_dtp")] = w(tot)
    v[ram("ctr_sum_dtp")] = w(rng.choice((tot, tot - 1, tot + 1, 0, 3, 4, 5, rng.getrandbits(16))))
    m9c = rng.getrandbits(8)
    v[ram("abc_cps_mecha")] = b(rng.choice((m9c, 0, rng.getrandbits(8))))
    c[cal("c_abc_max_cps_mecha")] = b(rng.choice((m9c, m9c + 1, m9c + 2, rng.getrandbits(8))))
    c[cal("c_abc_inc_cps_mecha")] = b(rng.choice((1, 2, rng.getrandbits(8))))
    for k in ("c_diagcp_mdl_bas_max", "c_diagcp_mdl_bas_min", "c_diagcp_mdl_bas_max_vap_chk"):
        c[cal(k)] = w(rng.choice((0, 0xFFFF, rng.getrandbits(16))))
    # the evacuation
    tg = rng.getrandbits(rng.choice((4, 16)))
    v[ram("t_dtp_grd_diagcp")] = w(tg)
    c[cal("c_t_dtp_grd_diagcp")] = w(rng.choice((tg, tg + 1, tg + 5, rng.getrandbits(16))))
    c[cal("c_maf_mmv_diagcp")] = w(rng.choice((0, 0xFFFF, rng.getrandbits(16))))
    fe = rng.getrandbits(16)
    v[ram("flow_sp_cps_ext")] = w(rng.choice((fe, 0, rng.getrandbits(16))))
    c[cal("c_maf_cps_sp_diagcp")] = w(rng.choice((fe, fe, rng.getrandbits(16))))
    v[ram("dtp_mv_old_evac")] = w(near(rng, mv))
    c[cal("c_dtp_mv_evac_dif")] = w(rng.choice((0, 1, -1, s16(rng))))
    c[cal("c_dtp_mv_evac_inc")] = w(rng.choice((0, 10, s16(rng))))
    v[ram("t_dly_dtp_evac_inc")] = b(rng.choice((0, 1, 2, rng.getrandbits(8))))
    v[ram("dtp_mv_ref")] = w(near(rng, mv))
    lam = s16(rng)
    v[ram("lam_bank_1_lam_up_ti_lam")] = w(lam)
    v[ram("lam_mv_1_diagcp")] = w(near(rng, lam))
    v[ram("lam_0_cp_vap_chk")] = w(lam + rng.randint(-200, 200))
    c[cal("c_lam_min_diagcp")] = w(rng.choice((-0x8000, 0, s16(rng))))
    # the leak DTC records' status bytes and done flags
    for k in range(4):
        v[0xD31C + 14 * k + 12] = b(rng.choice((0, 0, 3, rng.getrandbits(8))))
        v[0xD31C + 14 * k + 10] = b(rng.getrandbits(8))
    for k in ("dtc_ncpl_2_", "dtc_nrdy_2_", "dtc_nena_2_"):
        v[ram(k)] = w(rng.getrandbits(16))
    v[ram("sum_obd_diag_ram_sum_diagcp")] = w(rng.choice((0xFFFF, 0xFFFE, rng.getrandbits(16))))
    # the volume and diameter windows
    vol = rng.getrandbits(8)
    v[ram("diagcp_vol")] = b(vol)
    c[cal("c_diagcp_vol_min")] = b(near(rng, vol, 8))
    c[cal("c_diagcp_vol_max")] = b(near(rng, vol, 8))
    for k in ("c_diagcp_dia_min", "c_diagcp_dia_max", "c_diagcp_dia_min_vap_chk", "c_diagcp_dia_max_vap_chk"):
        c[cal(k)] = b(rng.choice((0, 0xFF, rng.getrandbits(8))))
    # the vapour check
    c[cal("c_lam_min_vap_chk")] = w(rng.choice((-0x8000, -200, -50, s16(rng))))
    c[cal("c_lam_max_vap_chk")] = w(rng.choice((0x7FFF, 200, 50, s16(rng))))
    c[cal("c_lam_cor_min_vap_chk")] = w(rng.choice((-100, -10, 0, s16(rng))))
    c[cal("c_lam_cor_max_vap_chk")] = w(rng.choice((100, 10, 0, s16(rng))))
    gs, cm = rng.getrandbits(16), rng.getrandbits(16)
    v[ram("cl_mmv_vap_chk_grd_sum")] = w(gs)
    v[ram("cl_mmv_vap_chk")] = w(cm)
    c[cal("c_cl_mmv_grd_max_vap_chk")] = w(rng.choice((gs, gs - 1, 0xFFFF, rng.getrandbits(16))))
    c[cal("c_cl_vap_chk_max")] = w(rng.choice((cm, cm - 1, 0xFFFF, rng.getrandbits(16))))
    v[ram("flow_sp_cps_vap_chk")] = w(rng.choice((0, rng.getrandbits(16))))
    tv = rng.getrandbits(8)
    v[ram("t_vap_chk")] = b(tv)
    c[cal("c_t_max_cps_vap_chk")] = b(rng.choice((tv, tv + 1, rng.getrandbits(8))))
    v[ram("maf_cps_dly_2_mmv")] = w(rng.choice((0, rng.getrandbits(16))))
    v[ram("t_dtp_grd_vap_chk")] = b(rng.choice((0, 1, rng.getrandbits(8))))
    v["cal"] = c
    if focus is not None:
        _focus(rng, focus, v, c, p, mv, lam)
    return v


def _focus(rng, st, v, c, p, mv, lam):
    """the state's preconditions in most runs"""
    for k in ("c_dtp_dyw_1", "c_dtp_dyw_2", "c_dtp_dyw_3", "c_dtp_dyw_4"):
        c[cal(k)] = w(0xFFFF if rng.random() < 0.9 else 0)
    v[ram("lv_cdn_diag_maf_dif_ch_int")] = w(rng.getrandbits(16) | (0x4000 if rng.random() < 0.95 else 0))
    r2 = rng.getrandbits(16)
    if rng.random() < 0.7:      # running (bit 8) or ended (bit 9), not idle
        r2 |= rng.choice((0x100, 0x200, 0x300))
    v[ram("lv_err_maf_tps_ratio_2")] = w(r2)
    if st in (1, 9) and rng.random() < 0.7:
        # the slope exact: one sample, the divisor 1, the limits on it
        s0, m0 = rng.randint(-200, 200), rng.randint(-200, 200)
        sl = s0 - m0
        v[ram("ctr_sum_dtp")] = w(1)
        v[ram("dtp_sum_diagcp")] = (s0 & 0xFFFFFFFF).to_bytes(4, "little")
        v[ram("dtp_mv_per_sword")] = w(m0)
        c[cal("c_t_1_dif_diagcp")] = b(2)
        c[cal("c_t_2_dif_diagcp")] = b(2)
        c[cal("c_dtp_slop_max")] = w(rng.choice((abs(sl), abs(sl) + 1, abs(sl) - 1)))
        c[cal("c_dtp_slop_min")] = w(rng.choice((sl, sl + 1, sl - 1)))
        v[ram("lv_err_maf_tps_ratio_2")] = w(r2 | 0x200)
        v[ram("lv_act_diagcps")] = w(rng.getrandbits(16) | (0xC0 if rng.random() < 0.7 else 0))
        n9a = rng.choice((1, 2, 3, 4))
        n99 = rng.choice((0, 1, 2, 3))
        v[ram("ctr_dtp_rec_diagcp")] = b(n9a)
        v[ram("ctr_prs_dyn_ok_diagcp")] = b(n99)
        c[cal("c_max_prs_dyn_diagcp")] = b(rng.choice((n9a, n9a + 1, n9a - 1)))
        c[cal("c_min_prs_dyn_diagcp")] = b(rng.choice((n99, n99 + 1, n99 - 1)))
        c[cal("c_max_dtp_rec_diagcp")] = b(rng.choice((n9a + 1, 0xFF)))
        if st == 9:
            v[ram("dtp_mv")] = w(rng.randint(0, 0x7FFF))
            c[cal("c_dtp_mv_min_diagcp")] = w(-0x8000)
            c[cal("c_dtp_diagcp")] = w(0x7FFF)
            v[ram("eol_state_diagcp")] = b(1)
    if st == 6 and rng.random() < 0.5:
        # the base model 0 (nothing integrated) against its minimum 0
        n = rng.choice((20, 100))       # the scale's divisor not 0
        v[ram("tot_dif_sig_bas")] = bytes(4)
        v[ram("ctr_sum_dtp")] = w(n)
        v[ram("tot_sum_dtp")] = w(n)
        v[ram("lv_diagcp_cdn_nok")] = w(rng.getrandbits(16) & ~4)
        c[cal("c_diagcp_mdl_bas_min")] = w(0)
        c[cal("c_diagcp_mdl_bas_max")] = w(rng.choice((0, 0xFFFF)))
        v[ram("intr_state_diagcp")] = w(rng.getrandbits(16) & ~4)
    if st == 8:
        if rng.random() < 0.4:
            mw = rng.getrandbits(16)
            v[ram("maf_word")] = w(mw)
            v[ram("maf_mmv_diagcp")] = w(mw)
            c[cal("c_maf_mmv_diagcp")] = w(rng.choice((0, 1)))
            v[ram("t_dtp_grd_diagcp")] = w(0)
            c[cal("c_t_dtp_grd_diagcp")] = w(5)
        fe = rng.getrandbits(16)
        v[ram("flow_sp_cps_ext")] = w(fe)
        c[cal("c_maf_cps_sp_diagcp")] = w(fe if rng.random() < 0.8 else fe + 1)
        if rng.random() < 0.7:
            v[ram("lv_err_maf_tps_ratio_2")] = w(r2 & ~0x0A00 | 0x100)
        v[ram("dtp_mv_old_evac")] = w(rng.choice((mv - 1, mv - 2, mv)))
        c[cal("c_dtp_mv_evac_dif")] = w(rng.choice((0, 1, 2)))
        c[cal("c_dtp_mv_evac_thd")] = w(rng.choice((mv, mv - 1, mv + 1, -0x8000)))
        v[ram("t_dly_dtp_evac_inc")] = b(rng.choice((0, 1, 1, 2)))
        ref = mv + rng.randint(-20, 20)
        v[ram("dtp_mv_ref")] = w(ref)
        c[cal("c_dtp_mv_evac_inc")] = w(rng.choice((abs(mv - ref), abs(mv - ref) - 1, abs(mv - ref) + 1)))
    if st == 10:
        dia = rng.getrandbits(8)
        if rng.random() < 0.8:
            c[cal("ip_fac_sqrt_diagcp_ar")] = b(dia) * 20
        v[ram("ctr_sum_dtp")] = w(5)
        v[ram("tot_sum_dtp")] = w(rng.choice((0, 5)))
        for k in ("c_diagcp_dia_min", "c_diagcp_dia_max", "c_diagcp_dia_min_vap_chk", "c_diagcp_dia_max_vap_chk"):
            c[cal(k)] = b(rng.choice((dia, dia - 1, dia + 1, 0, 0xFF)))
        if rng.random() < 0.6:
            v[ram("lv_diagcp_cdn_nok")] = w(rng.getrandbits(16) & ~4)
            v[ram("lv_act_diagcps")] = w(rng.getrandbits(16) & ~0x20)
    if st == 14:
        d = rng.randint(-150, 150)
        v[ram("lam_0_cp_vap_chk")] = w(lam + d)
        c[cal("c_lam_min_vap_chk")] = w(rng.choice((-d, -d + 1, -d - 1, -0x8000, -0x8000)))
        c[cal("c_lam_max_vap_chk")] = w(rng.choice((0x7FFF, 0x7FFF, -d, -d + 1)))
        c[cal("c_lam_cor_min_vap_chk")] = w(rng.choice((d, d - 1, d + 1)))
        c[cal("c_lam_cor_max_vap_chk")] = w(rng.choice((d, d - 1, d + 1, 0x7FFF)))
        if rng.random() < 0.7:
            v[ram("lam_bank_1_lam_up_lam_up_carrier")] = w(rng.getrandbits(16) & ~4 | 1)
        sp = rng.getrandbits(16)
        if rng.random() < 0.7:
            c[cal("ip_maf_cps_sp_vap_chk")] = w(sp) * 4
        v[ram("flow_sp_cps_vap_chk")] = w(rng.choice((sp, sp - 1, sp + 1, 0)))
        v[ram("t_vap_chk")] = b(0)
        c[cal("c_t_max_cps_vap_chk")] = b(rng.choice((0, 5)))
        if rng.random() < 0.6:
            c[cal("c_diagcp_mdl_bas_max_vap_chk")] = w(0)
        if rng.random() < 0.6:
            v[ram("lv_diagcp_cdn_nok")] = w(rng.getrandbits(16) & ~4 | 0x100)
            v[ram("lv_act_diagcps")] = w(rng.getrandbits(16) & ~0x20)


def focus(st):
    return lambda rng: inputs(rng, st)


TESTS = [Case("DiagCP_State_Dispatch", inputs, returns=(), runs=4000)] + \
        [Case("DiagCP_State_Dispatch", focus(st), returns=(), runs=500)
         for st in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15)]
