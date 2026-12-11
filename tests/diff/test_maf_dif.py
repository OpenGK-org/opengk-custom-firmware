"""asw/maf/maf_dif.c against the assembly it replaced (maf_dif.a66).

The diagnosis' gates (part load bit 9 and its last value, the errors, the
catalyst heating flags) random, and in half the runs open with the
steady-state windows (gradients, speed difference, torque) wide and the
differences and their limits around each other; the integrals near their
+-1F3FE0CH bounds or random, the segment counters near their limits. The
cooling fan's torque loss around its ramp limit. The reset at ignition
off runs every routine it calls as it is (the RAM kept as in
test_hi_iga).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from _syms import ram, cal                                     # noqa: E402
from difftest import Case                                      # noqa: E402

REF = "5e7c799"     # last commit with the assembly version


def w(x):
    return (x & 0xFFFF).to_bytes(2, "little")


def b(x):
    return bytes([x & 0xFF])


def l32(x):
    return (x & 0xFFFFFFFF).to_bytes(4, "little")


def flag(v, n, set_=0, clr=0):
    v[ram(n)] = w((int.from_bytes(v[ram(n)], "little") | set_) & ~clr)


def inputs(rng):
    lim = 0x01F3FE0C
    integ = lambda: rng.choice((lim, lim - 1, lim + 1, -lim, -lim + 1, -lim - 1, rng.getrandbits(20),  # noqa: E731
                                rng.getrandbits(32)))
    nseg = rng.getrandbits(4)
    v = {ram("maf_sp"): w(rng.getrandbits(16)), ram("maf_mes_fil"): w(rng.getrandbits(16)),
         ram("maf_im_mdl"): w(rng.getrandbits(16)), ram("maf_mes_fil_z"): w(rng.getrandbits(16)),
         ram("maf_im_mdl_z"): w(rng.getrandbits(16)),
         ram("maf_sp_z0"): b"".join(w(rng.getrandbits(16)) for _ in range(4)),
         ram("n_grd_z0"): bytes(rng.getrandbits(8) for _ in range(4)), ram("n_grd"): b(rng.getrandbits(8)),
         ram("maf_dif_diag_ch_int_1"): l32(integ()), ram("maf_dif_diag_ch_int_2"): l32(integ()),
         ram("nr_seg_ctr_maf_dif_diag_ch_1"): w(rng.choice((nseg, nseg + 1, rng.getrandbits(16)))),
         ram("nr_seg_ctr_maf_dif_diag_ch_2"): w(rng.choice((0xFFFF, nseg, nseg + 1, rng.getrandbits(16)))),
         ram("n_32"): b(rng.getrandbits(8)), ram("n_C93C"): w(rng.getrandbits(16)),
         ram("state_cfa"): b(rng.getrandbits(8)), ram("tq_loss_ecf"): w(rng.getrandbits(16)),
         ram("tqi_req_tra"): w(rng.getrandbits(16)), ram("fac_ch_red"): b(rng.getrandbits(8)),
         ram("tq_add_ch"): w(rng.getrandbits(16)), ram("n_dif"): w(rng.getrandbits(16)),
         ram("amp"): w(rng.getrandbits(16)), ram("t_ast"): w(rng.choice((100, 101, rng.getrandbits(16)))),
         ram("state_rbm_maf_dif_ch"): b(rng.getrandbits(8)),
         ram("ctr_comp_rbm_maf_dif_ch"): w(rng.getrandbits(16)),
         ram("ctr_cdn_rbm_maf_dif_ch"): w(rng.choice((rng.getrandbits(16), rng.getrandbits(4) + 1))),
         ram("state_fuel_req"): b(rng.choice((0, 2, rng.getrandbits(8)))),
         ram("maf_pwm_base"): w(rng.getrandbits(16)),
         ram("idx_cp_prs_ring"): b(rng.randrange(16)), ram("fmy_f_anz"): b(rng.randrange(6)),
         ram("seg_nr"): b(rng.randrange(4)), ram("conf_vs"): b(rng.choice((0, 1, 2))),
         ram("p_vs_meas"): w(0xCDEC), 0xCDEC + 6: w(0xE100) + w(0xE102) + w(0xE110),
         0xFF50: w(0), "T0": rng.getrandbits(16), "T1": rng.getrandbits(16),
         "cal": {cal("c_nr_seg_ctr_maf_dif_diag_ch"): w(nseg), cal("c_nr_seg_ast_maf_dif_diag_ch"): w(nseg),
                 cal("c_lgrd_tq_loss_ecf"): w(rng.getrandbits(rng.choice((4, 8, 15)))),
                 cal("c_n_min_tq_loss_ecf"): b(rng.getrandbits(8))}}
    for n in ("inj_ic_cyl0", "inj_ic_cyl1", "inj_ic_cyl2", "inj_ic_cyl3"):
        v[ram(n)] = b(2 * rng.randrange(10))
    for n in ("lv_pl", "lv_cdn_diag_maf_dif_ch_int", "lv_err_tps_det", "lv_cam_err", "lv_cps_err", "lv_dur_igc_0_err",
              "lv_amp_ad_rst", "lv_lam_lim_1_err", "state_lam_ctl", "lv_ch", "abs_def", "obd_sf", "lv_maf_trim",
              "state_out_req", "lv_conf_mis", "lv_ecu_stat"):
        v[ram(n)] = w(rng.getrandbits(16))
    if rng.random() < 0.5:
        # the diagnosis running, its steady-state windows wide open
        flag(v, "lv_pl", 0x200)
        flag(v, "lv_cdn_diag_maf_dif_ch_int", 0x400, 0x100)
        flag(v, "lv_ch", 8)
        flag(v, "abs_def", 0, 4)
        flag(v, "state_lam_ctl", 0, 1)
        for n, c in (("lv_err_tps_det", 0x10), ("lv_cam_err", 0x140A), ("lv_cps_err", 0x60),
                     ("lv_dur_igc_0_err", 0x6000), ("lv_amp_ad_rst", 0x800), ("lv_lam_lim_1_err", 0x80)):
            flag(v, n, 0, c)
        v[ram("amp")] = w(0xFFFF)
        v[ram("tq_add_ch")] = w(0x7FFF)
        v[ram("n_dif")] = w(rng.randint(-100, 100))
        v["cal"].update({cal("c_amp_min_cssm"): w(0), cal("c_maf_sp_grd_diag_ch"): w(0x7FFF),
                         cal("c_n_grd_diag_ch_min"): b(-128), cal("c_n_grd_diag_ch_max"): b(127),
                         cal("c_n_dif_diag_ch_min"): w(-0x8000), cal("c_n_dif_diag_ch_max"): w(0x7FFF),
                         cal("c_maf_mes_fil_dif_diag_ch"): w(rng.choice((0xFFFF, rng.getrandbits(10)))),
                         cal("c_maf_im_mdl_dif_diag_ch"): w(rng.choice((0xFFFF, rng.getrandbits(10)))),
                         cal("c_maf_dif_diag_ch_1"): w(rng.randint(-200, 200)),
                         cal("c_maf_dif_diag_ch_2"): w(rng.randint(-200, 200)),
                         cal("c_tq_add_ch_diag_hys"): w(0)})
        sp = rng.getrandbits(15)
        v[ram("maf_sp")] = w(sp)
        v[ram("maf_mes_fil")] = w(sp - rng.randint(-300, 300))
        v[ram("maf_im_mdl")] = w(sp - rng.randint(-300, 300))
        v[ram("maf_mes_fil_z")] = w(int.from_bytes(v[ram("maf_mes_fil")], "little") + rng.randint(-20, 20))
        v[ram("maf_im_mdl_z")] = w(int.from_bytes(v[ram("maf_im_mdl")], "little") + rng.randint(-20, 20))
    r = rng.random()
    if r < 0.2:
        # the first integral on its limit (both limit tables, 98836H and
        # 98846H, 8 words each, set to one value), the second above its own
        t = rng.randint(-0x7000, 0x7000)
        v["cal"][0x98836] = w(t) * 8
        v["cal"][0x98846] = w(t) * 8
        a = ((t + 0x8000) & 0xFFFF)
        a = (a - 0x10000 if a & 0x8000 else a) * 0x400
        v[ram("nr_seg_ctr_maf_dif_diag_ch_2")] = w(0xFFFF)
        v[ram("maf_dif_diag_ch_int_1")] = l32(a + rng.randint(-1, 1))
        v[ram("maf_dif_diag_ch_int_2")] = l32(a + 1)
    elif r < 0.4:
        # the fan's power 0 (954D1H): the loss ramps to 0, one step away
        v["cal"][0x954D1] = b(0)
        lg = rng.randint(1, 0x7FF)
        v["cal"][cal("c_lgrd_tq_loss_ecf")] = w(lg)
        v["cal"][cal("c_n_min_tq_loss_ecf")] = b(0)
        v[ram("n_32")] = b(rng.randint(1, 255))
        v[ram("tq_loss_ecf")] = w(rng.choice((-lg, lg)) + rng.randint(-1, 1))
    return v


TESTS = [Case("Diag_MAF_Dif_CH", inputs, returns=(), runs=8000),
         Case("Calc_TQ_Loss_ECF", inputs, returns=(), runs=2000),
         Case("Diag_DTC_MAF_Dif_Ch", inputs, returns=(), runs=300),
         Case("Calc_RBM_MAF_Dif_CH", inputs, returns=(), runs=2000),
         Case("Set_state_rbm_maf_dif_ch_204", inputs, returns=(), runs=100),
         Case("ClrBits_state_rbm_maf_dif_ch_20a", inputs, returns=(), runs=100),
         Case("Diag_MAF_TPS_Ratio_d1be", inputs, returns=(), runs=500)]
